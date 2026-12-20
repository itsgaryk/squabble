#pragma once
// Property schema of the XUI runtime classes, as the retail XUI library registers
// them. XUR files store property values by class and property index, so the
// reader needs the exact order and type of every property of every class in an
// element's class chain (base class first).
//
// Recovered from the class registrations in the statically linked XUI runtime of
// default.xex (XuiRegisterClass 0x824eaae8, callers 0x824eb0e8..0x824ee718) and
// the property-definition builders they reference (tables in .data at
// 0x82806xxx / 0x8285xxxx, 0x30 bytes per property: +0x00 flags, +0x10 name,
// +0x14 type). Only names, types and order are used here; no runtime code.
#include <cstddef>
#include <string_view>

namespace squabble::importer::xui {

// XUI property types (XUI_EPT_*), numbered as in the binary.
enum class PropType {
    Bool = 1,        // 1 byte
    Int = 2,         // 4 bytes, signed
    Uint = 3,        // 4 bytes
    Float = 4,       // 4 bytes
    String = 5,      // 2 bytes: 1-based index into STRN (0 = empty)
    Color = 6,       // 4 bytes ARGB
    Vector = 7,      // 4 bytes: index into VECT (3 floats)
    Quaternion = 8,  // 4 bytes: index into QUAT (4 floats)
    Object = 9,      // nested property set (2-byte count + property blocks)
    Custom = 10,     // 4 bytes: byte offset into CUST
};

struct PropDef {
    const char* name;
    PropType type;
    bool indexed;  // flag bit 0: value list, preceded by a packed count
    const PropDef* object;  // nested property set for PropType::Object
    std::size_t objectCount;
};

struct ClassDef {
    const char* name;
    const char* base;  // nullptr for XuiElement
    const PropDef* props;
    std::size_t propCount;
};

// nullptr when the class is not a built-in XUI class.
const ClassDef* FindClass(std::string_view name);
std::string_view TypeName(PropType type);

}  // namespace squabble::importer::xui
