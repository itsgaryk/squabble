#pragma once
// Word list with ratings and definitions, in Squabble's compact binary form
// (".dict"), written by squabble-import from media/Text/<Prefix>WordList.txt
// and the matching <Prefix>WordListRatings.txt.
//
// Original files (see quarrel-game docs/formats/text.md):
//  * WordList.txt: one word per line, each optionally followed by tag lines
//    "*<n> text": *0 usage label ("offensive"), *1 part of speech, *2 phrase,
//    *3 definition, *4 cross-reference prefix ("variant of"), *5 inflected form
//    of (base word). English is Latin-1, German is code page 850.
//  * WordListRatings.txt: one big-endian float per word, same order.
// CWordList (0x821a8a98 loads them) uses the index order, so it is preserved.
//
// .dict layout, all little-endian:
//   char magic[8] = "SQDICT01"; u32 version = 1; u32 count; u32 flags;
//   u32 poolSize; then count entries of {u32 wordOffset; u32 infoOffset
//   (0xFFFFFFFF = none); f32 rating; u32 entryFlags}; then the string pool of
//   NUL-terminated UTF-8 strings. Info is the entry's tag lines joined by '\n'.
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace engine::data {

class Dictionary {
public:
    enum EntryFlags : std::uint32_t {
        kOffensive = 1u << 0,  // has a "*0 offensive" tag
    };
    enum FileFlags : std::uint32_t {
        kHasRatings = 1u << 0,
        kHasInfo = 1u << 1,
    };

    struct Entry {
        std::string word;  // UTF-8
        std::string info;  // tag lines ("*1 n\n*3 ..."), empty if none
        float rating = 0;
        std::uint32_t flags = 0;
    };

    static constexpr char kMagic[9] = "SQDICT01";
    static constexpr std::uint32_t kVersion = 1;

    // Serialises entries to .dict bytes.
    static std::vector<std::uint8_t> Serialize(const std::vector<Entry>& entries,
                                               std::uint32_t fileFlags);

    Dictionary() = default;
    // The lookup index points into the string pool, so copies are not allowed
    // and moves rebuild it.
    Dictionary(const Dictionary&) = delete;
    Dictionary& operator=(const Dictionary&) = delete;
    Dictionary(Dictionary&& other) noexcept { *this = std::move(other); }
    Dictionary& operator=(Dictionary&& other) noexcept;

    bool load(std::span<const std::uint8_t> bytes, std::string* error = nullptr);

    std::size_t size() const { return records_.size(); }
    std::uint32_t fileFlags() const { return fileFlags_; }
    std::string_view word(std::size_t i) const;
    std::string_view info(std::size_t i) const;
    float rating(std::size_t i) const { return records_[i].rating; }
    std::uint32_t flags(std::size_t i) const { return records_[i].flags; }

    // Index of `word` (exact, case-sensitive), or -1.
    long find(std::string_view word) const;
    bool contains(std::string_view word) const { return find(word) >= 0; }

private:
    void buildIndex();

    struct Record {
        std::uint32_t word;
        std::uint32_t info;
        float rating;
        std::uint32_t flags;
    };
    std::vector<Record> records_;
    std::string pool_;
    std::uint32_t fileFlags_ = 0;
    std::unordered_map<std::string_view, std::uint32_t> index_;
};

}  // namespace engine::data
