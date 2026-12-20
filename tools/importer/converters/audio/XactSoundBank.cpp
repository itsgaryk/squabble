#include "XactSoundBank.h"

#include "XactReader.h"

#include <cstring>
#include <map>
#include <algorithm>

namespace squabble::import::xact {

const char* ToString(VariationType t) {
    switch (t) {
    case VariationType::Ordered: return "ordered";
    case VariationType::OrderedFromRandom: return "ordered_from_random";
    case VariationType::Random: return "random";
    case VariationType::RandomNoRepeats: return "random_no_repeats";
    case VariationType::Shuffle: return "shuffle";
    }
    return "ordered";
}

namespace {

void ReadWaveList(Reader& r, Event& e) {
    const uint32_t info = r.U32();
    const uint32_t count = info & 0xffff;
    e.variationType = static_cast<VariationType>((info >> 16) & 7);
    e.newWaveOnLoop = ((info >> 16) & 0x40) != 0;
    r.Skip(4); // unknown, always 0xffffffff in Quarrel
    e.waves.resize(count);
    for (WaveRef& w : e.waves) {
        w.waveIndex = r.U16();
        w.waveBank = r.U8();
        w.weightMin = r.U8();
        w.weightMax = r.U8();
    }
}

void ReadEffectVariation(Reader& r, Event& e, uint16_t contentVersion) {
    e.hasEffectVariation = true;
    e.minPitch = r.S16();
    e.maxPitch = r.S16();
    e.minVolumeDb = VolumeByteToDecibels(r.U8());
    e.maxVolumeDb = VolumeByteToDecibels(r.U8());
    if (contentVersion > 45) {
        e.minFrequency = r.F32();
        e.maxFrequency = r.F32();
        e.minQ = r.F32();
        e.maxQ = r.F32();
        e.variationFlags = r.U16();
    } else {
        // XACT 3.0 packed the flags in one byte with a different layout.
        const uint8_t old = r.U8();
        uint16_t f = 0;
        if (old & 0x01) f |= Event::kVarVolumeAdd;
        if (old & 0x04) f |= Event::kVarPitchAdd;
        if (old & 0x10) f |= Event::kVarPitchNewOnLoop;
        if (old & 0x20) f |= Event::kVarVolumeNewOnLoop;
        if (old & 0x40) f |= Event::kVarPitch;
        if (old & 0x80) f |= Event::kVarVolume;
        e.variationFlags = f;
    }
}

std::vector<Event> ReadEvents(Reader& r, uint16_t contentVersion) {
    const uint8_t count = r.U8();
    std::vector<Event> events(count);
    for (Event& e : events) {
        const uint32_t info = r.U32();
        e.randomOffsetMs = r.U16();
        e.type = static_cast<EventType>(info & 0x1f);
        e.timestampMs = uint16_t((info >> 5) & 0xffff);
        r.U8(); // separator, 0xff
        switch (e.type) {
        case EventType::Stop:
            e.flags = r.U8();
            break;
        case EventType::PlayWave:
        case EventType::PlayWaveEffectVariation: {
            e.flags = r.U8();
            WaveRef w;
            w.waveIndex = r.U16();
            w.waveBank = r.U8();
            e.waves.push_back(w);
            e.loopCount = r.U8();
            e.position = r.U16();
            e.angle = r.U16();
            if (e.type == EventType::PlayWaveEffectVariation) ReadEffectVariation(r, e, contentVersion);
            break;
        }
        case EventType::PlayWaveTrackVariation:
        case EventType::PlayWaveTrackEffectVariation:
            e.flags = r.U8();
            e.loopCount = r.U8();
            e.position = r.U16();
            e.angle = r.U16();
            if (e.type == EventType::PlayWaveTrackEffectVariation) ReadEffectVariation(r, e, contentVersion);
            ReadWaveList(r, e);
            break;
        case EventType::Pitch:
        case EventType::Volume:
        case EventType::PitchRepeating:
        case EventType::VolumeRepeating:
            e.valueSettings = r.U8();
            if (e.valueSettings & 1) {
                e.rampInitialValue = r.F32();
                e.rampInitialSlope = r.F32();
                e.rampSlopeDelta = r.F32();
                e.rampDurationMs = r.U16();
            } else {
                e.equationFlags = r.U8();
                e.value1 = r.F32();
                e.value2 = r.F32();
                r.Skip(5);
                if (e.type == EventType::PitchRepeating || e.type == EventType::VolumeRepeating) {
                    e.repeats = r.U16();
                    e.frequencyMs = r.U16();
                }
            }
            break;
        case EventType::Marker:
            e.marker = r.U32();
            break;
        case EventType::MarkerRepeating:
            e.marker = r.U32();
            e.repeats = r.U16();
            e.frequencyMs = r.U16();
            break;
        default:
            throw FormatError("unknown XACT event type " + std::to_string(int(e.type)));
        }
    }
    return events;
}

std::vector<uint32_t> ReadCodes(Reader& r) {
    std::vector<uint32_t> codes(r.U8());
    for (uint32_t& c : codes) c = r.U32();
    return codes;
}

} // namespace

SoundBank ParseSoundBank(std::span<const uint8_t> file) {
    if (file.size() < 4) throw FormatError("file too small for a sound bank");
    SoundBank sb;
    if (std::memcmp(file.data(), "KBDS", 4) == 0) sb.bigEndian = true;
    else if (std::memcmp(file.data(), "SDBK", 4) == 0) sb.bigEndian = false;
    else throw FormatError("not an XACT sound bank (bad magic)");

    Reader r(file, sb.bigEndian, 4);
    sb.contentVersion = r.U16();
    sb.toolVersion = r.U16();
    if (sb.contentVersion < 45 || sb.toolVersion != 43)
        throw FormatError("sound bank version " + std::to_string(sb.contentVersion) + "/" + std::to_string(sb.toolVersion) + " not supported (need XACT 3)");
    r.Skip(2 + 8); // CRC, last modified
    sb.platform = r.U8();
    const uint16_t simpleCount = r.U16();
    const uint16_t complexCount = r.U16();
    r.Skip(2);
    r.U16(); // total cue count (rounded); simple + complex is authoritative
    const uint8_t waveBankCount = r.U8();
    const uint16_t soundCount = r.U16();
    r.Skip(2 + 2); // cue name table length, unknown
    const int32_t simpleOffset = r.S32();
    const int32_t complexOffset = r.S32();
    const int32_t cueNameOffset = r.S32();
    r.Skip(4);
    const int32_t variationOffset = r.S32();
    r.S32(); // transition tables (interactive audio, unused by Quarrel)
    const int32_t waveBankNameOffset = r.S32();
    r.S32(); // cue name hash table
    const int32_t cueNameIndexOffset = r.S32();
    const int32_t soundOffset = r.S32();
    sb.name = r.FixedString(64);

    r.Seek(size_t(waveBankNameOffset));
    for (uint8_t i = 0; i < waveBankCount; ++i) sb.waveBankNames.push_back(r.FixedString(64));

    std::map<uint32_t, int32_t> soundByOffset;
    if (soundCount) r.Seek(size_t(soundOffset));
    for (uint16_t i = 0; i < soundCount; ++i) {
        Sound s;
        s.offset = uint32_t(r.Pos());
        s.flags = r.U8();
        s.category = r.U16();
        s.volumeDb = VolumeByteToDecibels(r.U8());
        s.pitchCents = r.S16();
        s.priority = r.U8();
        r.U16(); // entry length
        uint8_t trackCount = 1;
        if (s.flags & Sound::kFlagComplex) {
            trackCount = r.U8();
            s.tracks.resize(trackCount);
        } else {
            Track t;
            Event e;
            e.type = EventType::PlayWave;
            WaveRef w;
            w.waveIndex = r.U16();
            w.waveBank = r.U8();
            e.waves.push_back(w);
            t.events.push_back(e);
            s.tracks.push_back(std::move(t));
        }
        if (s.flags & (Sound::kFlagRpc | Sound::kFlagTrackRpc | 0x08)) {
            const size_t start = r.Pos();
            const uint16_t length = r.U16();
            if (s.flags & Sound::kFlagRpc) s.rpcCodes = ReadCodes(r);
            if (s.flags & Sound::kFlagTrackRpc)
                for (Track& t : s.tracks) t.rpcCodes = ReadCodes(r);
            r.Seek(start + length);
        }
        if (s.flags & Sound::kFlagDsp) {
            r.Skip(2);
            s.dspCodes = ReadCodes(r);
        }
        if (s.flags & Sound::kFlagComplex) {
            std::vector<uint32_t> eventOffsets;
            for (Track& t : s.tracks) {
                t.volumeDb = VolumeByteToDecibels(r.U8());
                eventOffsets.push_back(r.U32());
                if (sb.contentVersion > 45) {
                    const uint16_t filter = r.U16();
                    t.filterType = (filter & 1) ? uint8_t((filter >> 1) & 3) : 0xff;
                    t.filterQ = uint8_t(filter >> 8);
                    t.filterFrequency = r.U16();
                }
            }
            // Event lists follow the track headers; the next sound starts after them.
            size_t end = r.Pos();
            for (size_t k = 0; k < s.tracks.size(); ++k) {
                r.Seek(eventOffsets[k]);
                s.tracks[k].events = ReadEvents(r, sb.contentVersion);
                end = std::max(end, r.Pos());
            }
            r.Seek(end);
        }
        soundByOffset[s.offset] = int32_t(sb.sounds.size());
        sb.sounds.push_back(std::move(s));
    }
    auto soundIndex = [&](uint32_t offset) {
        auto it = soundByOffset.find(offset);
        if (it == soundByOffset.end()) throw FormatError("reference to unknown sound at offset " + std::to_string(offset));
        return it->second;
    };

    if (simpleCount) r.Seek(size_t(simpleOffset));
    for (uint16_t i = 0; i < simpleCount; ++i) {
        Cue c;
        c.flags = r.U8();
        c.sound = soundIndex(r.U32());
        sb.cues.push_back(c);
    }
    if (complexCount) r.Seek(size_t(complexOffset));
    std::vector<std::pair<size_t, uint32_t>> pendingVariations;
    for (uint16_t i = 0; i < complexCount; ++i) {
        Cue c;
        c.complex = true;
        c.flags = r.U8();
        const uint32_t code = r.U32();
        r.U32(); // transition table offset
        c.instanceLimit = r.U8();
        c.fadeInMs = r.U16();
        c.fadeOutMs = r.U16();
        c.maxInstanceBehavior = r.U8() >> 3;
        if (c.flags & Cue::kFlagSingleSound) c.sound = soundIndex(code);
        else pendingVariations.emplace_back(sb.cues.size(), code);
        sb.cues.push_back(c);
    }

    // Variation tables are stored back to back, one per variation cue.
    if (!pendingVariations.empty()) {
        std::map<uint32_t, int32_t> tableByOffset;
        r.Seek(size_t(variationOffset));
        for (size_t t = 0; t < pendingVariations.size(); ++t) {
            VariationTable vt;
            const uint32_t at = uint32_t(r.Pos());
            const uint32_t info = r.U32();
            const uint32_t count = info & 0xffff;
            vt.type = static_cast<VariationType>((info >> 16) & 7);
            vt.kind = static_cast<VariationTable::Kind>((info >> 19) & 7);
            r.Skip(2);
            vt.variable = r.S16();
            vt.entries.resize(count);
            for (VariationEntry& e : vt.entries) {
                switch (vt.kind) {
                case VariationTable::Kind::Wave: {
                    WaveRef w;
                    w.waveIndex = r.U16();
                    w.waveBank = r.U8();
                    e.weightMin = w.weightMin = r.U8();
                    e.weightMax = w.weightMax = r.U8();
                    e.wave = w;
                    break;
                }
                case VariationTable::Kind::Sound:
                    e.sound = soundIndex(r.U32());
                    e.weightMin = r.U8();
                    e.weightMax = r.U8();
                    break;
                case VariationTable::Kind::Interactive:
                    e.sound = soundIndex(r.U32());
                    e.variableMin = r.F32();
                    e.variableMax = r.F32();
                    e.linger = r.U32();
                    break;
                case VariationTable::Kind::CompactWave: {
                    WaveRef w;
                    w.waveIndex = r.U16();
                    w.waveBank = r.U8();
                    e.wave = w;
                    break;
                }
                default:
                    throw FormatError("unknown variation table kind " + std::to_string(int(vt.kind)));
                }
            }
            tableByOffset[at] = int32_t(sb.variations.size());
            sb.variations.push_back(std::move(vt));
        }
        for (auto& [cueIndex, code] : pendingVariations) {
            auto it = tableByOffset.find(code);
            if (it == tableByOffset.end()) throw FormatError("cue refers to unknown variation table");
            sb.cues[cueIndex].variation = it->second;
        }
    }

    if (cueNameOffset != -1) {
        for (size_t i = 0; i < sb.cues.size(); ++i) {
            r.Seek(size_t(cueNameIndexOffset) + i * 6);
            sb.cues[i].name = r.CStringAt(r.U32());
        }
    }
    return sb;
}

} // namespace squabble::import::xact
