// XZP / XUR readers. Layout recovered from the XUI runtime loader in default.xex
// (XUR load 0x82514d00, element reader 0x82514a00, property reader 0x82514530,
// timeline reader 0x82513f80, keyframe reader 0x82513da8); see docs/formats/xui.md.
#include "XuiFormats.h"

#include <cstdio>
#include <cstring>
#include <map>
#include <stdexcept>

#include "XuiSchema.h"

namespace squabble::importer::xui {

namespace json = engine::json;

namespace {

struct ParseError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

class Reader {
public:
    Reader(std::span<const std::uint8_t> d, std::size_t pos, std::size_t end) : d_(d), p_(pos), end_(end) {}

    std::size_t pos() const { return p_; }
    std::uint8_t u8() {
        need(1);
        return d_[p_++];
    }
    std::uint16_t u16() {
        need(2);
        std::uint16_t v = static_cast<std::uint16_t>(d_[p_] << 8 | d_[p_ + 1]);
        p_ += 2;
        return v;
    }
    std::uint32_t u32() {
        need(4);
        std::uint32_t v = static_cast<std::uint32_t>(d_[p_]) << 24 | static_cast<std::uint32_t>(d_[p_ + 1]) << 16 |
                          static_cast<std::uint32_t>(d_[p_ + 2]) << 8 | d_[p_ + 3];
        p_ += 4;
        return v;
    }
    float f32() {
        std::uint32_t u = u32();
        float f;
        std::memcpy(&f, &u, 4);
        return f;
    }
    // Packed count: a byte < 0x80 is the value; otherwise its low 7 bits give
    // the number of big-endian bytes that follow (0x825134c0).
    std::uint32_t packed() {
        std::uint8_t b = u8();
        if (!(b & 0x80)) return b;
        std::uint32_t n = b & 0x7f, v = 0;
        if (n > 4) throw ParseError("bad packed integer");
        for (std::uint32_t i = 0; i < n; ++i) v = v << 8 | u8();
        return v;
    }

private:
    void need(std::size_t n) const {
        if (p_ + n > end_) throw ParseError("unexpected end of data");
    }
    std::span<const std::uint8_t> d_;
    std::size_t p_;
    std::size_t end_;
};

std::uint32_t BE32(std::span<const std::uint8_t> d, std::size_t o) {
    return static_cast<std::uint32_t>(d[o]) << 24 | static_cast<std::uint32_t>(d[o + 1]) << 16 |
           static_cast<std::uint32_t>(d[o + 2]) << 8 | d[o + 3];
}
std::uint16_t BE16(std::span<const std::uint8_t> d, std::size_t o) {
    return static_cast<std::uint16_t>(d[o] << 8 | d[o + 1]);
}

// UTF-16BE -> UTF-8.
std::string Utf16ToUtf8(std::span<const std::uint8_t> d, std::size_t o, std::size_t chars) {
    std::string out;
    for (std::size_t i = 0; i < chars; ++i) {
        std::uint32_t c = BE16(d, o + 2 * i);
        if (c >= 0xd800 && c < 0xdc00 && i + 1 < chars) {
            std::uint32_t lo = BE16(d, o + 2 * (i + 1));
            if (lo >= 0xdc00 && lo < 0xe000) {
                c = 0x10000 + ((c - 0xd800) << 10) + (lo - 0xdc00);
                ++i;
            }
        }
        if (c < 0x80) {
            out += static_cast<char>(c);
        } else if (c < 0x800) {
            out += static_cast<char>(0xc0 | c >> 6);
            out += static_cast<char>(0x80 | (c & 0x3f));
        } else if (c < 0x10000) {
            out += static_cast<char>(0xe0 | c >> 12);
            out += static_cast<char>(0x80 | (c >> 6 & 0x3f));
            out += static_cast<char>(0x80 | (c & 0x3f));
        } else {
            out += static_cast<char>(0xf0 | c >> 18);
            out += static_cast<char>(0x80 | (c >> 12 & 0x3f));
            out += static_cast<char>(0x80 | (c >> 6 & 0x3f));
            out += static_cast<char>(0x80 | (c & 0x3f));
        }
    }
    return out;
}

std::string ColorString(std::uint32_t argb) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "#%08X", argb);
    return buf;
}

struct Section {
    std::uint32_t offset = 0, size = 0;
    bool present = false;
};

class XurDecoder {
public:
    explicit XurDecoder(std::span<const std::uint8_t> d) : d_(d) {}

    json::Value decode() {
        if (d_.size() < 0x14 || std::memcmp(d_.data(), "XUIB", 4) != 0) throw ParseError("not a XUIB file");
        std::uint32_t version = BE32(d_, 4);
        std::uint32_t flags = BE32(d_, 8);
        std::uint16_t tool = BE16(d_, 0xc);
        std::uint32_t fileSize = BE32(d_, 0xe);
        std::uint16_t sectionCount = BE16(d_, 0x12);
        if (version != 5) throw ParseError("unsupported XUR version " + std::to_string(version));
        if (tool != 0xc) throw ParseError("unsupported XUR tool version");
        if (fileSize != d_.size()) throw ParseError("file size mismatch");
        std::size_t p = 0x14;
        if (flags & 1) p += 0x28;  // extended header: element/string/keyframe counts (allocation hints)
        Section strn, vect, quat, cust, data;
        for (std::uint16_t i = 0; i < sectionCount; ++i) {
            if (p + 12 > d_.size()) throw ParseError("section table truncated");
            Section s{BE32(d_, p + 4), BE32(d_, p + 8), true};
            if (static_cast<std::uint64_t>(s.offset) + s.size > d_.size()) throw ParseError("section out of range");
            const std::uint8_t* t = d_.data() + p;
            if (!std::memcmp(t, "STRN", 4)) strn = s;
            else if (!std::memcmp(t, "VECT", 4)) vect = s;
            else if (!std::memcmp(t, "QUAT", 4)) quat = s;
            else if (!std::memcmp(t, "CUST", 4)) cust = s;
            else if (!std::memcmp(t, "DATA", 4)) data = s;
            p += 12;
        }
        if (!strn.present || !data.present) throw ParseError("missing STRN or DATA section");
        // STRN: u16 length + UTF-16BE characters, referenced 1-based.
        for (std::size_t q = strn.offset; q < strn.offset + strn.size;) {
            if (q + 2 > strn.offset + strn.size) throw ParseError("string table truncated");
            std::size_t n = BE16(d_, q);
            if (q + 2 + 2 * n > strn.offset + strn.size) throw ParseError("string table truncated");
            strings_.push_back(Utf16ToUtf8(d_, q + 2, n));
            q += 2 + 2 * n;
        }
        if (vect.present) vect_ = vect;
        if (quat.present) quat_ = quat;
        if (cust.present) cust_ = cust;

        Reader r(d_, data.offset, data.offset + data.size);
        json::Value root = element(r, nullptr);
        if (r.pos() != data.offset + data.size) throw ParseError("trailing bytes in DATA");
        json::Value doc = json::Value::MakeObject();
        doc.set("format", "squabble.xui");
        doc.set("version", 1);
        doc.set("root", std::move(root));
        return doc;
    }

private:
    const std::string& str(std::uint32_t index) const {
        static const std::string empty;
        if (index == 0) return empty;
        if (index > strings_.size()) throw ParseError("string index out of range");
        return strings_[index - 1];
    }

    json::Value vector(std::uint32_t index) const {
        if (!vect_.present || (static_cast<std::uint64_t>(index) + 1) * 12 > vect_.size)
            throw ParseError("vector index out of range");
        Reader r(d_, vect_.offset + index * 12, vect_.offset + vect_.size);
        json::Value v = json::Value::MakeArray();
        for (int i = 0; i < 3; ++i) v.push(json::Value::FromFloat(r.f32()));
        return v;
    }

    json::Value quaternion(std::uint32_t index) const {
        if (!quat_.present || (static_cast<std::uint64_t>(index) + 1) * 16 > quat_.size)
            throw ParseError("quaternion index out of range");
        Reader r(d_, quat_.offset + index * 16, quat_.offset + quat_.size);
        json::Value v = json::Value::MakeArray();
        for (int i = 0; i < 4; ++i) v.push(json::Value::FromFloat(r.f32()));
        return v;
    }

    // CUST holds the XuiFigure paths: u32 byte size, f32 width, f32 height,
    // u32 point count, then per point x, y, control1 x, y, control2 x, y.
    // Segment i is a cubic from point i via its two controls to point i + 1.
    json::Value custom(std::uint32_t offset) const {
        if (!cust_.present || offset >= cust_.size) throw ParseError("custom data offset out of range");
        Reader r(d_, cust_.offset + offset, cust_.offset + cust_.size);
        std::uint32_t size = r.u32();
        json::Value v = json::Value::MakeObject();
        if (size < 16) throw ParseError("custom data too small");
        v.set("width", json::Value::FromFloat(r.f32()));
        v.set("height", json::Value::FromFloat(r.f32()));
        std::uint32_t count = r.u32();
        if (12 + static_cast<std::uint64_t>(count) * 24 > size) throw ParseError("figure point count exceeds data");
        json::Value pts = json::Value::MakeArray();
        for (std::uint32_t i = 0; i < count; ++i) {
            json::Value pt = json::Value::MakeArray();
            for (int k = 0; k < 6; ++k) pt.push(json::Value::FromFloat(r.f32()));
            pts.push(std::move(pt));
        }
        v.set("points", std::move(pts));
        return v;
    }

    json::Value scalar(Reader& r, PropType type) const {
        switch (type) {
            case PropType::Bool: return json::Value(r.u8() != 0);
            case PropType::Int: return json::Value(static_cast<std::int32_t>(r.u32()));
            case PropType::Uint: return json::Value(r.u32());
            case PropType::Float: return json::Value::FromFloat(r.f32());
            case PropType::String: return json::Value(str(r.u16()));
            case PropType::Color: return json::Value(ColorString(r.u32()));
            case PropType::Vector: return vector(r.u32());
            case PropType::Quaternion: return quaternion(r.u32());
            case PropType::Custom: return custom(r.u32());
            case PropType::Object: break;
        }
        throw ParseError("unexpected property type");
    }

    // One class level: a mask-size byte (low 3 bits: 0, 1, 2 or 4), the mask
    // itself (big-endian, bit i = property i present), then each present value.
    void propertyBlock(Reader& r, const PropDef* defs, std::size_t count, json::Value& out) const {
        std::uint8_t head = r.u8();
        std::uint32_t maskBytes = head & 7, mask = 0;
        if (maskBytes != 0 && maskBytes != 1 && maskBytes != 2 && maskBytes != 4)
            throw ParseError("bad property mask size");
        for (std::uint32_t i = 0; i < maskBytes; ++i) mask = mask << 8 | r.u8();
        if (maskBytes == 0) return;
        for (std::size_t i = 0; i < count && i < 32; ++i) {
            if (!(mask >> i & 1)) continue;
            const PropDef& def = defs[i];
            std::uint32_t n = def.indexed ? r.packed() : 1;
            json::Value values = json::Value::MakeArray();
            for (std::uint32_t k = 0; k < n; ++k) {
                if (def.type == PropType::Object) {
                    r.u16();  // number of properties set in the nested object (allocation hint)
                    json::Value obj = json::Value::MakeObject();
                    propertyBlock(r, def.object, def.objectCount, obj);
                    values.push(std::move(obj));
                } else {
                    values.push(scalar(r, def.type));
                }
            }
            if (def.indexed) out.set(def.name, std::move(values));
            else out.set(def.name, values[std::size_t{0}]);
        }
        if (count < 32 && (mask >> count) != 0) throw ParseError("property mask names unknown properties");
    }

    static std::vector<const ClassDef*> chain(const std::string& cls) {
        std::vector<const ClassDef*> c;
        const ClassDef* def = FindClass(cls);
        if (!def) throw ParseError("unknown XUI class '" + cls + "'");
        while (def) {
            c.insert(c.begin(), def);
            def = def->base ? FindClass(def->base) : nullptr;
        }
        return c;
    }

    json::Value element(Reader& r, const json::Value* /*parent*/) {
        std::string cls = str(r.u16());
        std::uint8_t flags = r.u8();
        json::Value e = json::Value::MakeObject();
        e.set("class", cls);
        auto classes = chain(cls);
        json::Value props = json::Value::MakeObject();
        if (flags & 1) {
            r.u16();  // total number of properties set (allocation hint)
            for (const ClassDef* c : classes) propertyBlock(r, c->props, c->propCount, props);
        }
        if (const json::Value* id = props.find("Id")) e.set("id", id->asString());
        e.set("props", std::move(props));
        std::vector<std::pair<std::string, std::string>> childIds;  // id -> class
        if (flags & 2) {
            std::uint32_t n = r.u32();
            json::Value children = json::Value::MakeArray();
            for (std::uint32_t i = 0; i < n; ++i) {
                json::Value c = element(r, &e);
                childIds.emplace_back(c["id"].asString(), c["class"].asString());
                children.push(std::move(c));
            }
            e.set("children", std::move(children));
        }
        if (flags & 4) timelines(r, e, childIds);
        return e;
    }

    void timelines(Reader& r, json::Value& e, const std::vector<std::pair<std::string, std::string>>& childIds) {
        static const char* kCommands[] = {"play", "stop", "goto", "gotoAndPlay", "gotoAndStop"};
        std::uint32_t frames = r.u32();
        json::Value named = json::Value::MakeArray();
        for (std::uint32_t i = 0; i < frames; ++i) {
            json::Value f = json::Value::MakeObject();
            f.set("name", str(r.u16()));
            f.set("time", r.u32());
            std::uint8_t cmd = r.u8();
            f.set("command", cmd < 5 ? json::Value(kCommands[cmd]) : json::Value(cmd));
            f.set("target", str(r.u16()));
            named.push(std::move(f));
        }
        e.set("namedFrames", std::move(named));
        if (childIds.empty()) return;  // timelines only exist for elements with children
        std::uint32_t count = r.u32();
        json::Value list = json::Value::MakeArray();
        for (std::uint32_t t = 0; t < count; ++t) {
            json::Value tl = json::Value::MakeObject();
            std::string target = str(r.u16());
            tl.set("element", target);
            std::string targetClass;
            for (auto& [id, c] : childIds)
                if (id == target) targetClass = c;
            if (targetClass.empty()) throw ParseError("timeline for unknown child '" + target + "'");
            auto classes = chain(targetClass);
            std::uint32_t propCount = r.u32();
            json::Value props = json::Value::MakeArray();
            std::vector<PropType> types;
            for (std::uint32_t i = 0; i < propCount; ++i) {
                // Property reference (0x82513b48): depth byte (bit 7: an index
                // follows), then class level counted from the element's own class
                // towards XuiElement, property index, and one more index per
                // nested object level.
                std::uint8_t head = r.u8();
                std::uint32_t depth = head & 0x7f;
                if (depth == 0) throw ParseError("empty timeline property path");
                std::uint8_t level = r.u8(), index = r.u8();
                if (level >= classes.size()) throw ParseError("timeline class level out of range");
                const ClassDef* c = classes[classes.size() - 1 - level];
                if (index >= c->propCount) throw ParseError("timeline property index out of range");
                const PropDef* def = &c->props[index];
                std::string path = def->name;
                for (std::uint32_t k = 1; k < depth; ++k) {
                    std::uint8_t sub = r.u8();
                    if (def->type != PropType::Object || sub >= def->objectCount)
                        throw ParseError("bad nested timeline property");
                    def = &def->object[sub];
                    path += '.';
                    path += def->name;
                }
                json::Value p = json::Value::MakeObject();
                p.set("path", path);
                if (head & 0x80) p.set("index", r.u32());
                props.push(std::move(p));
                types.push_back(def->type);
            }
            tl.set("props", std::move(props));
            std::uint32_t keys = r.u32();
            json::Value kfs = json::Value::MakeArray();
            static const char* kInterp[] = {"linear", "none", "ease"};
            for (std::uint32_t k = 0; k < keys; ++k) {
                json::Value kf = json::Value::MakeObject();
                kf.set("time", r.u32());
                std::uint8_t interp = r.u8();
                kf.set("interpolation", interp < 3 ? json::Value(kInterp[interp]) : json::Value(interp));
                kf.set("easeIn", static_cast<std::int8_t>(r.u8()));
                kf.set("easeOut", static_cast<std::int8_t>(r.u8()));
                kf.set("easeScale", static_cast<std::int8_t>(r.u8()));
                json::Value values = json::Value::MakeArray();
                for (PropType ty : types) {
                    if (ty == PropType::Object || ty == PropType::Custom) values.push(nullptr);
                    else values.push(scalar(r, ty));
                }
                kf.set("values", std::move(values));
                kfs.push(std::move(kf));
            }
            tl.set("keyframes", std::move(kfs));
            list.push(std::move(tl));
        }
        e.set("timelines", std::move(list));
    }

    std::span<const std::uint8_t> d_;
    std::vector<std::string> strings_;
    Section vect_, quat_, cust_;
};

}  // namespace

std::optional<XzpArchive> ReadXzp(std::span<const std::uint8_t> d, std::string* error) {
    auto fail = [&](const char* msg) -> std::optional<XzpArchive> {
        if (error) *error = msg;
        return std::nullopt;
    };
    // Header: "XUIZ", u32 version (1), u32 archive size, u32 reserved,
    // u32 directory size (from offset 0x16), u16 entry count; then per entry
    // u32 size, u32 offset (relative to the end of the directory), u8 name
    // length and the UTF-16BE name. File data follows the directory.
    if (d.size() < 0x16 || std::memcmp(d.data(), "XUIZ", 4) != 0) return fail("not a XUIZ archive");
    XzpArchive a;
    a.version = BE32(d, 4);
    if (a.version != 1) return fail("unsupported XUIZ version");
    std::uint16_t count = BE16(d, 0x14);
    std::size_t p = 0x16;
    std::vector<XzpEntry> entries;
    for (std::uint16_t i = 0; i < count; ++i) {
        if (p + 9 > d.size()) return fail("directory truncated");
        XzpEntry e;
        e.size = BE32(d, p);
        e.offset = BE32(d, p + 4);
        std::size_t len = d[p + 8];
        p += 9;
        if (p + 2 * len > d.size()) return fail("directory truncated");
        e.name = Utf16ToUtf8(d, p, len);
        p += 2 * len;
        entries.push_back(std::move(e));
    }
    for (XzpEntry& e : entries) {
        std::uint64_t abs = static_cast<std::uint64_t>(p) + e.offset;
        if (abs + e.size > d.size()) return fail("entry out of range");
        e.offset = static_cast<std::uint32_t>(abs);
    }
    a.entries = std::move(entries);
    return a;
}

std::optional<json::Value> ReadXur(std::span<const std::uint8_t> data, std::string* error) {
    try {
        return XurDecoder(data).decode();
    } catch (const ParseError& e) {
        if (error) *error = e.what();
        return std::nullopt;
    }
}

}  // namespace squabble::importer::xui
