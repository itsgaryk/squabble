#include "XactWaveBank.h"

#include "XactReader.h"

#include <algorithm>

namespace squabble::import::xact {

WaveFormat WaveFormat::FromMini(uint32_t mini) {
    // WAVEBANKMINIWAVEFORMAT bitfield: tag:2 channels:3 rate:18 blockAlign:8 bits:1.
    WaveFormat f;
    f.codec = static_cast<WaveCodec>(mini & 3);
    f.channels = (mini >> 2) & 7;
    f.sampleRate = (mini >> 5) & 0x3ffff;
    f.blockAlign = (mini >> 23) & 0xff;
    f.bitsPerSample = (mini >> 31) ? 16 : 8;
    return f;
}

std::span<const uint8_t> WaveBank::EntryData(const WaveEntry& e) const {
    if (size_t(e.playOffset) + e.playLength > waveData.size())
        throw FormatError("wave entry '" + e.name + "' extends past the wave data segment");
    return waveData.subspan(e.playOffset, e.playLength);
}

WaveBank ParseWaveBank(std::span<const uint8_t> file) {
    if (file.size() < 4) throw FormatError("file too small for a wave bank");
    WaveBank bank;
    if (std::memcmp(file.data(), "DNBW", 4) == 0) bank.bigEndian = true;
    else if (std::memcmp(file.data(), "WBND", 4) == 0) bank.bigEndian = false;
    else throw FormatError("not an XACT wave bank (bad magic)");

    Reader r(file, bank.bigEndian, 4);
    bank.version = r.U32();
    if (bank.version < 42) throw FormatError("wave bank tool version " + std::to_string(bank.version) + " not supported (need XACT 3)");
    bank.headerVersion = r.U32();
    struct Segment { uint32_t offset, length; } seg[5];
    for (auto& s : seg) { s.offset = r.U32(); s.length = r.U32(); }
    enum { kBankData, kEntryMeta, kSeekTables, kEntryNames, kWaveData };

    r.Seek(seg[kBankData].offset);
    bank.flags = r.U32();
    const uint32_t count = r.U32();
    bank.name = r.FixedString(64);
    const uint32_t metaSize = r.U32();
    const uint32_t nameSize = r.U32();
    bank.alignment = r.U32();
    const uint32_t compactFormat = r.U32();
    // 8 bytes build time follow; unused.

    if (size_t(seg[kWaveData].offset) + seg[kWaveData].length > file.size())
        throw FormatError("wave data segment extends past end of file");
    bank.waveData = file.subspan(seg[kWaveData].offset, seg[kWaveData].length);

    bank.entries.resize(count);
    const bool compact = (bank.flags & WaveBank::kFlagCompact) != 0;
    for (uint32_t i = 0; i < count; ++i) {
        WaveEntry& e = bank.entries[i];
        r.Seek(size_t(seg[kEntryMeta].offset) + size_t(i) * metaSize);
        if (compact) {
            // 21-bit offset in alignment units, 11-bit length deviation.
            const uint32_t v = r.U32();
            e.format = WaveFormat::FromMini(compactFormat);
            e.playOffset = (v & 0x1fffff) * bank.alignment;
            e.flags = 0;
            continue; // lengths fixed up below
        }
        uint32_t fields[6] = {0, compactFormat, 0, 0, 0, 0};
        const uint32_t n = std::min<uint32_t>(metaSize / 4, 6);
        for (uint32_t k = 0; k < n; ++k) fields[k] = r.U32();
        e.flags = fields[0] & 0xf;
        e.durationSamples = fields[0] >> 4;
        e.format = WaveFormat::FromMini(fields[1]);
        e.playOffset = fields[2];
        e.playLength = fields[3];
        e.loopStart = fields[4];
        e.loopLength = fields[5];
    }
    if (compact) {
        for (uint32_t i = 0; i < count; ++i) {
            r.Seek(size_t(seg[kEntryMeta].offset) + size_t(i) * metaSize);
            const uint32_t deviation = r.U32() >> 21;
            const uint32_t end = (i + 1 < count) ? bank.entries[i + 1].playOffset : seg[kWaveData].length;
            bank.entries[i].playLength = end - bank.entries[i].playOffset - deviation;
        }
    }
    if ((bank.flags & WaveBank::kFlagEntryNames) && seg[kEntryNames].length && nameSize) {
        for (uint32_t i = 0; i < count; ++i) {
            r.Seek(size_t(seg[kEntryNames].offset) + size_t(i) * nameSize);
            bank.entries[i].name = r.FixedString(nameSize);
        }
    }
    for (const WaveEntry& e : bank.entries) bank.EntryData(e); // validate bounds
    return bank;
}

} // namespace squabble::import::xact
