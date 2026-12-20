// Converters for Quarrel's readable data: levels, LittlePeople animations,
// word lists with ratings, and game text.
#include "DataConverters.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <set>

#include "TextEncoding.h"
#include "Xml.h"
#include "core/Converter.h"

namespace squabble::importer::data {

using namespace engine::data;

namespace {

// Attribute helper that records which attributes were consumed, so leftovers
// can be reported (the shipped data has none; mods might).
class Attrs {
public:
    Attrs(const xml::Element& e, std::vector<std::string>& warnings)
        : e_(e), warnings_(warnings) {}
    ~Attrs() {
        for (const auto& [k, v] : e_.attributes)
            if (!used_.count(k))
                warnings_.push_back("line " + std::to_string(e_.line) + ": ignored attribute " +
                                    e_.name + "." + k + "=\"" + v + "\"");
    }

    const std::string* get(const char* key) {
        used_.insert(key);
        return e_.attribute(key);
    }
    float number(const char* key, float fallback) {
        const std::string* v = get(key);
        if (!v || v->empty()) return fallback;
        char* end = nullptr;
        double d = std::strtod(v->c_str(), &end);
        if (end == v->c_str()) {
            warnings_.push_back("line " + std::to_string(e_.line) + ": " + e_.name + "." + key +
                                " is not a number: \"" + *v + "\"");
            return fallback;
        }
        return static_cast<float>(d);
    }
    int integer(const char* key, int fallback) {
        return static_cast<int>(number(key, static_cast<float>(fallback)));
    }
    std::string string(const char* key) {
        const std::string* v = get(key);
        return v ? *v : std::string();
    }
    // "true"/"false" (any case); anything else -> fallback.
    bool boolean(const char* key, bool fallback) {
        const std::string* v = get(key);
        if (!v) return fallback;
        std::string l = ToLower(*v);
        if (l == "true" || l == "1") return true;
        if (l == "false" || l == "0") return false;
        return fallback;
    }
    Vec3 vec(Vec3 fallback) {
        return {number("X", fallback.x), number("Y", fallback.y), number("Z", fallback.z)};
    }
    bool has(const char* key) const { return e_.attribute(key) != nullptr; }

private:
    const xml::Element& e_;
    std::vector<std::string>& warnings_;
    std::set<std::string> used_;
};

void Unknown(const xml::Element& parent, const xml::Element& child,
             std::vector<std::string>& warnings) {
    warnings.push_back("line " + std::to_string(child.line) + ": ignored <" + child.name +
                       "> in <" + parent.name + ">");
}

bool ParseObject(const xml::Element& e, LevelObject& o, std::vector<std::string>& w) {
    {
        Attrs a(e, w);
        o.name = a.string("Name");
        o.model = a.string("ModelName");
        o.transparent = a.boolean("Transparent", false);
        o.lit = a.boolean("Lit", true);
    }
    for (const xml::Element& c : e.children) {
        if (c.name == "Object") {
            LevelObject child;
            if (!ParseObject(c, child, w)) return false;
            o.children.push_back(std::move(child));
            continue;
        }
        Attrs a(c, w);
        if (c.name == "Pos") {
            o.position = a.vec({0, 0, 0});
        } else if (c.name == "Scale") {
            o.scale = a.vec({1, 1, 1});
        } else if (c.name == "Rot") {
            o.rotation = a.vec({0, 0, 0});
        } else if (c.name == "Glow") {
            o.glow = std::array<int, 3>{a.integer("R", 0), a.integer("G", 0), a.integer("B", 0)};
        } else if (c.name == "Particle") {
            o.particles.push_back(a.integer("Type", 0));
        } else if (c.name == "TerritoryInfo") {
            LevelTerritory t;
            t.player = a.integer("Player", -1);
            t.startingPeople = a.integer("StartingPeople", 0);
            for (const xml::Element& tc : c.children) {
                Attrs ta(tc, w);
                if (tc.name == "Join") {
                    LevelJoin j;
                    j.territory = ta.string("Territory");
                    j.position = ta.vec({0, 0, 0});
                    // CMap::LoadLevel: Attackable == "false" -> join type 1, else 3.
                    const std::string* att = ta.get("Attackable");
                    j.attackable = !(att && *att == "false");
                    t.joins.push_back(std::move(j));
                } else if (tc.name == "Home") {
                    t.home = ta.vec({0, 0, 0});
                } else {
                    Unknown(c, tc, w);
                }
            }
            o.territory = std::move(t);
        } else {
            Unknown(e, c, w);
        }
    }
    return true;
}

}  // namespace

bool ParseLevel(std::string_view text, std::string_view name, Level& level,
                std::vector<std::string>& warnings, std::string& error) {
    xml::Document doc;
    if (!xml::Parse(text, doc, error)) return false;
    if (doc.declaration != "QUARRELLEVELDATA" || doc.root.name != "QuarrelLevel") {
        error = "not a QUARRELLEVELDATA file";
        return false;
    }
    level = Level{};
    level.name = std::string(name);
    for (const xml::Element& c : doc.root.children) {
        if (c.name == "LevelInfo") {
            Attrs a(c, warnings);
            level.numPlayers = a.integer("NumPlayers", 0);
        } else if (c.name == "Object") {
            LevelObject o;
            if (!ParseObject(c, o, warnings)) return false;
            level.objects.push_back(std::move(o));
        } else if (c.name == "Camera") {
            LevelCamera cam;
            {
                Attrs a(c, warnings);
                cam.name = a.string("Name");
                cam.fps = a.number("FPS", 30);
                cam.type = a.integer("TYPE", 0);
            }
            for (const xml::Element& f : c.children) {
                if (f.name != "Frame") {
                    Unknown(c, f, warnings);
                    continue;
                }
                Attrs a(f, warnings);
                CameraFrame frame;
                frame.position = a.vec({0, 0, 0});
                frame.look[0] = a.number("LX", 0);
                frame.look[1] = a.number("LY", 0);
                frame.look[2] = a.number("LZ", 0);
                if (a.has("LW")) {
                    frame.hasW = true;
                    frame.look[3] = a.number("LW", 0);
                }
                if (a.has("D")) frame.distance = a.number("D", 0);
                cam.frames.push_back(frame);
            }
            level.cameras.push_back(std::move(cam));
        } else {
            Unknown(doc.root, c, warnings);
        }
    }
    return true;
}

bool ParseLittlePerson(std::string_view text, std::string_view name, LittlePersonAnimation& anim,
                       std::vector<std::string>& warnings, std::string& error) {
    xml::Document doc;
    if (!xml::Parse(text, doc, error)) return false;
    if (doc.declaration != "QUARRELLITTLEPERSONDATA" || doc.root.name != "QuarrelLittlePerson") {
        error = "not a QUARRELLITTLEPERSONDATA file";
        return false;
    }
    anim = LittlePersonAnimation{};
    anim.name = std::string(name);
    {
        Attrs a(doc.root, warnings);
        anim.fps = a.number("FPS", 30);
    }
    for (const xml::Element& p : doc.root.children) {
        if (p.name != "Part") {
            Unknown(doc.root, p, warnings);
            continue;
        }
        LittlePersonPart part;
        {
            Attrs a(p, warnings);
            part.name = a.string("Name");
        }
        for (const xml::Element& f : p.children) {
            if (f.name != "Frame") {
                Unknown(p, f, warnings);
                continue;
            }
            Attrs a(f, warnings);
            LittlePersonFrame frame;
            frame.x = a.number("X", 0);
            frame.y = a.number("Y", 0);
            frame.z = a.number("Z", 0);
            frame.sx = a.number("SX", 0);
            frame.sy = a.number("SY", 0);
            frame.rotation = a.number("R", 0);
            if (const std::string* m = a.get("M"); m && !m->empty()) {
                auto it = std::find(anim.materials.begin(), anim.materials.end(), *m);
                frame.material = static_cast<int>(it - anim.materials.begin());
                if (it == anim.materials.end()) anim.materials.push_back(*m);
            }
            part.frames.push_back(frame);
        }
        anim.parts.push_back(std::move(part));
    }
    return true;
}

bool ParseWordList(std::string_view text, std::span<const std::uint8_t> ratings,
                   WordListEncoding encoding, std::vector<Dictionary::Entry>& entries,
                   std::vector<std::string>& warnings, std::string& error) {
    auto decode = [&](std::string_view s) {
        return encoding == WordListEncoding::Cp850 ? text::Cp850ToUtf8(s) : text::Latin1ToUtf8(s);
    };
    entries.clear();
    std::size_t start = 0;
    while (start < text.size()) {
        std::size_t end = text.find('\n', start);
        if (end == std::string_view::npos) end = text.size();
        std::string_view line = text.substr(start, end - start);
        start = end + 1;
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        if (line.empty()) continue;
        if (line.front() == '*') {
            if (entries.empty()) {
                warnings.push_back("tag line before the first word");
                continue;
            }
            Dictionary::Entry& e = entries.back();
            if (!e.info.empty()) e.info.push_back('\n');
            e.info += decode(line);
            if (line.substr(0, 3) == "*0 " && line.find("offensive") != std::string_view::npos)
                e.flags |= Dictionary::kOffensive;
            continue;
        }
        Dictionary::Entry e;
        e.word = decode(line);
        entries.push_back(std::move(e));
    }
    if (!ratings.empty()) {
        if (ratings.size() != entries.size() * 4) {
            error = "ratings hold " + std::to_string(ratings.size() / 4) + " values for " +
                    std::to_string(entries.size()) + " words";
            return false;
        }
        for (std::size_t i = 0; i < entries.size(); ++i) {
            const std::uint8_t* p = &ratings[i * 4];
            std::uint32_t u = std::uint32_t(p[0]) << 24 | std::uint32_t(p[1]) << 16 |
                              std::uint32_t(p[2]) << 8 | p[3];
            float f;
            std::memcpy(&f, &u, 4);
            entries[i].rating = f;
        }
    }
    return true;
}

bool ParseGameText(std::span<const std::uint8_t> bytes, StringTable& table,
                   std::vector<std::string>& warnings, std::string& error) {
    if (bytes.size() < 2 || bytes[0] != 0xFF || bytes[1] != 0xFE) {
        error = "expected UTF-16LE text with a byte order mark";
        return false;
    }
    std::string text = text::Utf16LeToUtf8(bytes);
    std::size_t start = 0;
    int record = 0;
    while (start < text.size()) {
        std::size_t end = text.find("\r\n", start);
        std::size_t next = end == std::string::npos ? text.size() : end + 2;
        if (end == std::string::npos) end = text.size();
        std::string_view rec(text.data() + start, end - start);
        start = next;
        ++record;
        if (!rec.empty() && rec.back() == '\r') rec.remove_suffix(1);  // last record ends in CR
        if (rec.empty()) continue;
        std::size_t tab = rec.find('\t');
        if (tab == std::string_view::npos) {
            warnings.push_back("record " + std::to_string(record) + " has no tab: " +
                               std::string(rec.substr(0, 40)));
            continue;
        }
        std::string key(rec.substr(0, tab));
        if (table.find(key)) warnings.push_back("duplicate key " + key + " (last wins)");
        table.set(std::move(key), std::string(rec.substr(tab + 1)));
    }
    return true;
}

// ------------------------------------------------------------ converters

namespace {

std::string Stem(std::string_view path) {
    std::size_t slash = path.rfind('/');
    std::string_view name = slash == std::string_view::npos ? path : path.substr(slash + 1);
    std::size_t dot = name.rfind('.');
    return std::string(dot == std::string_view::npos ? name : name.substr(0, dot));
}

void ForwardWarnings(ConvertContext& ctx, const std::vector<std::string>& warnings) {
    for (const std::string& w : warnings) ctx.warn(w);
}

class LevelConverter final : public Converter {
public:
    std::string_view name() const override { return "levels"; }
    bool match(std::string_view path) const override {
        return GlobMatch("media/Levels/*.txt", path);
    }
    bool convert(const std::string& path, ConvertContext& ctx) override {
        auto text = ctx.source.readText(path);
        if (!text) return ctx.error("cannot read");
        Level level;
        std::vector<std::string> warnings;
        std::string error;
        if (!ParseLevel(*text, Stem(path), level, warnings, error)) return ctx.error(error);
        ForwardWarnings(ctx, warnings);
        if (!ctx.out.writeJson(OutputPath(path, ".json"), LevelToJson(level)))
            return ctx.error("cannot write");
        return true;
    }
};

class LittlePeopleConverter final : public Converter {
public:
    std::string_view name() const override { return "littlepeople"; }
    bool match(std::string_view path) const override {
        return GlobMatch("media/LittlePeople/*.txt", path);
    }
    bool convert(const std::string& path, ConvertContext& ctx) override {
        auto text = ctx.source.readText(path);
        if (!text) return ctx.error("cannot read");
        LittlePersonAnimation anim;
        std::vector<std::string> warnings;
        std::string error;
        if (!ParseLittlePerson(*text, Stem(path), anim, warnings, error)) return ctx.error(error);
        ForwardWarnings(ctx, warnings);
        // Frames are arrays of numbers; compact output keeps the files small.
        if (!ctx.out.writeJson(OutputPath(path, ".json"), LittlePersonToJson(anim), -1))
            return ctx.error("cannot write");
        return true;
    }
};

// <Prefix>WordList.txt + <Prefix>WordListRatings.txt -> Text/<Prefix>WordList.dict.
class WordListConverter final : public Converter {
public:
    std::string_view name() const override { return "wordlist"; }
    bool match(std::string_view path) const override {
        return GlobMatch("media/Text/*WordList.txt", path) ||
               GlobMatch("media/Text/*WordListRatings.txt", path);
    }
    bool convert(const std::string& path, ConvertContext& ctx) override {
        if (HasExtension(path, "Ratings.txt")) {
            // Consumed together with its word list.
            std::string list = path.substr(0, path.size() - std::strlen("Ratings.txt")) + ".txt";
            if (!ctx.source.exists(list)) ctx.warn("ratings without a word list");
            return true;
        }
        auto text = ctx.source.readText(path);
        if (!text) return ctx.error("cannot read");
        std::string ratingsPath = path.substr(0, path.size() - 4) + "Ratings.txt";
        Bytes ratings;
        if (auto r = ctx.source.read(ratingsPath)) ratings = std::move(*r);
        else ctx.warn("no ratings file; ratings default to 0");
        WordListEncoding enc = HasPrefix(Stem(path), "German") ? WordListEncoding::Cp850
                                                                : WordListEncoding::Latin1;
        std::vector<Dictionary::Entry> entries;
        std::vector<std::string> warnings;
        std::string error;
        if (!ParseWordList(*text, ratings, enc, entries, warnings, error)) return ctx.error(error);
        ForwardWarnings(ctx, warnings);
        std::uint32_t flags = ratings.empty() ? 0 : Dictionary::kHasRatings;
        for (const auto& e : entries)
            if (!e.info.empty()) {
                flags |= Dictionary::kHasInfo;
                break;
            }
        if (!ctx.out.write(OutputPath(path, ".dict"), Dictionary::Serialize(entries, flags)))
            return ctx.error("cannot write");
        return true;
    }
};

class GameTextConverter final : public Converter {
public:
    std::string_view name() const override { return "gametext"; }
    bool match(std::string_view path) const override {
        return GlobMatch("media/Text/GameText/*.txt", path);
    }
    bool convert(const std::string& path, ConvertContext& ctx) override {
        auto bytes = ctx.source.read(path);
        if (!bytes) return ctx.error("cannot read");
        StringTable table;
        std::string stem = Stem(path);
        table.language = HasPrefix(stem, "GameText") ? stem.substr(8) : stem;
        std::vector<std::string> warnings;
        std::string error;
        if (!ParseGameText(*bytes, table, warnings, error)) return ctx.error(error);
        ForwardWarnings(ctx, warnings);
        if (!ctx.out.writeJson(OutputPath(path, ".json"), StringTableToJson(table)))
            return ctx.error("cannot write");
        return true;
    }
};

}  // namespace

}  // namespace squabble::importer::data

SQUABBLE_IMPORT_CONVERTER(squabble::importer::data::LevelConverter)
SQUABBLE_IMPORT_CONVERTER(squabble::importer::data::LittlePeopleConverter)
SQUABBLE_IMPORT_CONVERTER(squabble::importer::data::WordListConverter)
SQUABBLE_IMPORT_CONVERTER(squabble::importer::data::GameTextConverter)
