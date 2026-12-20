#pragma once
// Conversions from the original text encodings to UTF-8.
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace squabble::importer::text {

void AppendUtf8(std::string& out, std::uint32_t codepoint);

// ISO-8859-1: every byte is the code point. (English word lists.)
std::string Latin1ToUtf8(std::string_view bytes);
// IBM code page 850. (German word lists: 0x81 'ü', 0x82 'é', 0x84 'ä', 0x94 'ö', ...)
std::string Cp850ToUtf8(std::string_view bytes);
// UTF-16 little-endian, BOM skipped; unpaired surrogates become U+FFFD.
// (GameText files, ArcadeInfo.xml.)
std::string Utf16LeToUtf8(std::span<const std::uint8_t> bytes);

}  // namespace squabble::importer::text
