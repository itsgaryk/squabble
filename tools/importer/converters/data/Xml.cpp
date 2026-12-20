#include "Xml.h"

#include <cctype>

namespace squabble::importer::xml {

const std::string* Element::attribute(std::string_view key) const {
    for (const auto& a : attributes)
        if (a.first == key) return &a.second;
    return nullptr;
}

const Element* Element::child(std::string_view key) const {
    for (const Element& c : children)
        if (c.name == key) return &c;
    return nullptr;
}

namespace {

class Parser {
public:
    Parser(std::string_view s, std::string& error) : s_(s), error_(error) {}

    bool document(Document& doc) {
        skipMisc(&doc);
        if (!at('<')) return fail("expected root element");
        if (!element(doc.root, 0)) return false;
        skipMisc(nullptr);
        if (pos_ < s_.size()) return fail("content after root element");
        return true;
    }

private:
    static constexpr int kMaxDepth = 256;

    bool fail(const std::string& msg) {
        int line = 1;
        for (std::size_t i = 0; i < pos_ && i < s_.size(); ++i)
            if (s_[i] == '\n') ++line;
        error_ = "line " + std::to_string(line) + ": " + msg;
        return false;
    }

    // Current line; positions only move forward, so count incrementally.
    int line() {
        for (; linePos_ < pos_ && linePos_ < s_.size(); ++linePos_)
            if (s_[linePos_] == '\n') ++line_;
        return line_;
    }

    bool at(char c) const { return pos_ < s_.size() && s_[pos_] == c; }
    bool startsWith(std::string_view p) const { return s_.substr(pos_, p.size()) == p; }

    void skipWs() {
        while (pos_ < s_.size() && std::isspace(static_cast<unsigned char>(s_[pos_]))) ++pos_;
    }

    static bool nameChar(char c) {
        return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-' || c == '.' ||
               c == ':';
    }

    std::string name() {
        std::size_t start = pos_;
        while (pos_ < s_.size() && nameChar(s_[pos_])) ++pos_;
        return std::string(s_.substr(start, pos_ - start));
    }

    static std::string decodeEntities(std::string_view v) {
        std::string out;
        for (std::size_t i = 0; i < v.size(); ++i) {
            if (v[i] == '&') {
                static const std::pair<std::string_view, char> kEntities[] = {
                    {"&amp;", '&'}, {"&lt;", '<'}, {"&gt;", '>'}, {"&quot;", '"'}, {"&apos;", '\''}};
                bool done = false;
                for (const auto& [ent, ch] : kEntities) {
                    if (v.substr(i, ent.size()) == ent) {
                        out.push_back(ch);
                        i += ent.size() - 1;
                        done = true;
                        break;
                    }
                }
                if (done) continue;
            }
            out.push_back(v[i]);
        }
        return out;
    }

    // Attributes up to (not including) '>', '/>' or '?>'.
    bool attributes(std::vector<std::pair<std::string, std::string>>& out) {
        while (true) {
            skipWs();
            if (pos_ >= s_.size()) return fail("unterminated tag");
            char c = s_[pos_];
            if (c == '>' || c == '/' || c == '?') return true;
            std::string key = name();
            if (key.empty()) return fail(std::string("unexpected character '") + c + "' in tag");
            skipWs();
            if (!at('=')) {  // valueless attribute
                out.emplace_back(std::move(key), std::string());
                continue;
            }
            ++pos_;
            skipWs();
            if (!at('"') && !at('\'')) return fail("expected quoted value for " + key);
            char q = s_[pos_++];
            std::size_t end = s_.find(q, pos_);
            if (end == std::string_view::npos) return fail("unterminated value for " + key);
            out.emplace_back(std::move(key), decodeEntities(s_.substr(pos_, end - pos_)));
            pos_ = end + 1;
        }
    }

    // Skips whitespace, comments, <?...> declarations and <!...> directives.
    // The first declaration is recorded in `doc`.
    void skipMisc(Document* doc) {
        while (true) {
            skipWs();
            if (startsWith("<!--")) {
                std::size_t end = s_.find("-->", pos_ + 4);
                pos_ = end == std::string_view::npos ? s_.size() : end + 3;
            } else if (startsWith("<?")) {
                pos_ += 2;
                std::string n = name();
                std::vector<std::pair<std::string, std::string>> attrs;
                if (!attributes(attrs)) {  // tolerate junk: skip to '>'
                    std::size_t end = s_.find('>', pos_);
                    pos_ = end == std::string_view::npos ? s_.size() : end + 1;
                    error_.clear();
                } else {
                    if (at('?')) ++pos_;
                    if (at('>')) ++pos_;
                }
                if (doc && doc->declaration.empty()) {
                    doc->declaration = n;
                    doc->declarationAttributes = std::move(attrs);
                }
            } else if (startsWith("<!")) {
                std::size_t end = s_.find('>', pos_);
                pos_ = end == std::string_view::npos ? s_.size() : end + 1;
            } else {
                return;
            }
        }
    }

    bool element(Element& e, int depth) {
        if (depth > kMaxDepth) return fail("nesting too deep");
        e.line = line();
        ++pos_;  // '<'
        e.name = name();
        if (e.name.empty()) return fail("expected element name");
        if (!attributes(e.attributes)) return false;
        if (startsWith("/>")) {
            pos_ += 2;
            return true;
        }
        if (!at('>')) return fail("expected '>' after <" + e.name);
        ++pos_;
        while (true) {
            // Text content is not used by Quarrel's files; skip it.
            while (pos_ < s_.size() && s_[pos_] != '<') ++pos_;
            if (pos_ >= s_.size()) return fail("missing </" + e.name + ">");
            if (startsWith("<!--") || startsWith("<?") || startsWith("<!")) {
                skipMisc(nullptr);
                continue;
            }
            if (startsWith("</")) {
                pos_ += 2;
                std::string closing = name();
                skipWs();
                if (!at('>')) return fail("expected '>' in closing tag");
                ++pos_;
                if (closing != e.name)
                    return fail("</" + closing + "> does not match <" + e.name + ">");
                return true;
            }
            e.children.emplace_back();
            if (!element(e.children.back(), depth + 1)) return false;
        }
    }

    std::string_view s_;
    std::size_t pos_ = 0;
    std::size_t linePos_ = 0;
    int line_ = 1;
    std::string& error_;
};

}  // namespace

bool Parse(std::string_view text, Document& doc, std::string& error) {
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF &&
        static_cast<unsigned char>(text[1]) == 0xBB && static_cast<unsigned char>(text[2]) == 0xBF)
        text.remove_prefix(3);
    doc = Document{};
    error.clear();
    return Parser(text, error).document(doc);
}

}  // namespace squabble::importer::xml
