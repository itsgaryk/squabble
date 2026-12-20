#include "core/Converter.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>

namespace squabble::importer {

namespace {

char Lower(char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); }

bool SafeRelative(std::string_view p) {
    if (p.empty() || p.front() == '/' || p.front() == '\\') return false;
    if (p.find(':') != std::string_view::npos) return false;  // drive letters
    std::size_t start = 0;
    while (start <= p.size()) {
        std::size_t end = p.find_first_of("/\\", start);
        if (end == std::string_view::npos) end = p.size();
        std::string_view part = p.substr(start, end - start);
        if (part.empty() || part == "." || part == "..") return false;
        start = end + 1;
    }
    return true;
}

}  // namespace

AssetWriter::AssetWriter(std::filesystem::path root) : root_(std::move(root)) {}

void AssetWriter::setCurrent(std::string source, std::string converter) {
    currentSource_ = std::move(source);
    currentConverter_ = std::move(converter);
}

bool AssetWriter::write(std::string_view relPath, std::span<const std::uint8_t> data) {
    if (!SafeRelative(relPath)) return false;
    std::filesystem::path full = root_ / std::filesystem::path(std::string(relPath));
    std::error_code ec;
    std::filesystem::create_directories(full.parent_path(), ec);
    std::ofstream f(full, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    if (!f) return false;
    std::string rel(relPath);
    std::replace(rel.begin(), rel.end(), '\\', '/');
    // Re-writing a path replaces its record.
    auto it = std::find_if(records_.begin(), records_.end(),
                           [&](const OutputRecord& r) { return r.path == rel; });
    OutputRecord rec{rel, currentSource_, currentConverter_, data.size()};
    if (it != records_.end()) *it = rec;
    else records_.push_back(std::move(rec));
    return true;
}

bool AssetWriter::write(std::string_view relPath, std::string_view text) {
    return write(relPath, std::span<const std::uint8_t>(
                              reinterpret_cast<const std::uint8_t*>(text.data()), text.size()));
}

bool AssetWriter::writeJson(std::string_view relPath, const engine::json::Value& value,
                            int indent) {
    std::string text = value.dump(indent);
    text.push_back('\n');
    return write(relPath, std::string_view(text));
}

void ConvertContext::warn(std::string_view message) {
    std::string m = currentPath + ": " + std::string(message);
    if (verbose) std::fprintf(stderr, "warning: %s\n", m.c_str());
    warnings.push_back(std::move(m));
}

bool ConvertContext::error(std::string_view message) {
    std::string m = currentPath + ": " + std::string(message);
    std::fprintf(stderr, "error: %s\n", m.c_str());
    errors.push_back(std::move(m));
    return false;
}

ConverterRegistry& ConverterRegistry::instance() {
    static ConverterRegistry registry;
    return registry;
}

bool ConverterRegistry::add(std::unique_ptr<Converter> converter) {
    converters_.push_back(std::move(converter));
    std::sort(converters_.begin(), converters_.end(), [](const auto& a, const auto& b) {
        if (a->priority() != b->priority()) return a->priority() > b->priority();
        return a->name() < b->name();
    });
    return true;
}

Converter* ConverterRegistry::find(std::string_view path) const {
    for (const auto& c : converters_)
        if (c->match(path)) return c.get();
    return nullptr;
}

bool HasExtension(std::string_view path, std::string_view ext) {
    if (path.size() < ext.size()) return false;
    std::string_view tail = path.substr(path.size() - ext.size());
    for (std::size_t i = 0; i < ext.size(); ++i)
        if (Lower(tail[i]) != Lower(ext[i])) return false;
    return true;
}

bool HasPrefix(std::string_view path, std::string_view prefix) {
    if (path.size() < prefix.size()) return false;
    for (std::size_t i = 0; i < prefix.size(); ++i)
        if (Lower(path[i]) != Lower(prefix[i])) return false;
    return true;
}

bool GlobMatch(std::string_view pat, std::string_view s) {
    if (pat.empty()) return s.empty();
    if (pat.substr(0, 2) == "**") {
        std::string_view rest = pat.substr(2);
        for (std::size_t i = 0; i <= s.size(); ++i)
            if (GlobMatch(rest, s.substr(i))) return true;
        return false;
    }
    if (pat.front() == '*') {
        std::string_view rest = pat.substr(1);
        for (std::size_t i = 0; i <= s.size(); ++i) {
            if (GlobMatch(rest, s.substr(i))) return true;
            if (i < s.size() && s[i] == '/') break;
        }
        return false;
    }
    if (s.empty()) return false;
    if (pat.front() != '?' && Lower(pat.front()) != Lower(s.front())) return false;
    return GlobMatch(pat.substr(1), s.substr(1));
}

std::string OutputPath(std::string_view packagePath, std::string_view newExtension) {
    std::string out(packagePath);
    std::replace(out.begin(), out.end(), '\\', '/');
    if (HasPrefix(out, "media/")) out.erase(0, 6);
    if (!newExtension.empty()) {
        std::size_t slash = out.rfind('/');
        std::size_t dot = out.rfind('.');
        if (dot != std::string::npos && (slash == std::string::npos || dot > slash))
            out.erase(dot);
        out += newExtension;
    }
    return out;
}

}  // namespace squabble::importer
