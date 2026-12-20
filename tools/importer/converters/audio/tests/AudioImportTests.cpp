// Unit tests for the XACT converter. Banks are synthesised here byte by byte;
// no game data is used. With QUARREL_PACKAGE set to an extracted package the
// real banks are parsed too (structure checks only).
#include "AudioConverter.h"
#include "XactReader.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace squabble::import;
using namespace squabble::import::xact;

static int g_failures = 0;
#define CHECK(c)                                                                 \
    do {                                                                         \
        if (!(c)) {                                                              \
            std::fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #c); \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

namespace {

// Big-endian byte builder with back-patching.
struct Bytes {
    std::vector<uint8_t> v;
    size_t Pos() const { return v.size(); }
    Bytes& U8(uint32_t x) { v.push_back(uint8_t(x)); return *this; }
    Bytes& U16(uint32_t x) { U8(x >> 8); return U8(x); }
    Bytes& U32(uint32_t x) { U16(x >> 16); return U16(x); }
    Bytes& F32(float f) { uint32_t b; std::memcpy(&b, &f, 4); return U32(b); }
    Bytes& Str(const char* s, size_t fixed) {
        size_t n = std::strlen(s);
        for (size_t i = 0; i < fixed; ++i) U8(i < n ? uint8_t(s[i]) : 0);
        return *this;
    }
    Bytes& CStr(const char* s) { while (*s) U8(uint8_t(*s++)); return U8(0); }
    Bytes& Tag(const char* t) { return Str(t, 4); }
    void Patch32(size_t at, uint32_t x) { for (int i = 0; i < 4; ++i) v[at + i] = uint8_t(x >> (24 - 8 * i)); }
    void Pad(size_t align) { while (v.size() % align) U8(0); }
};

uint32_t MiniFormat(uint32_t tag, uint32_t ch, uint32_t rate, uint32_t align, uint32_t bits16) {
    return tag | ch << 2 | rate << 5 | align << 23 | bits16 << 31;
}

std::vector<uint8_t> MakeWaveBank() {
    Bytes b;
    b.Tag("DNBW").U32(46).U32(44);
    const size_t segs = b.Pos();
    for (int i = 0; i < 10; ++i) b.U32(0);
    const size_t bankData = b.Pos();
    b.U32(0x00010000).U32(2).Str("Synth", 64).U32(24).U32(64).U32(4).U32(0).U32(0).U32(0);
    const size_t meta = b.Pos();
    // entry 0: mono 16-bit PCM, 4 samples. entry 1: stereo XMA, 1000 samples, looped.
    b.U32(4u << 4).U32(MiniFormat(0, 1, 22050, 2, 1)).U32(0).U32(8).U32(0).U32(0);
    b.U32(1000u << 4).U32(MiniFormat(1, 2, 44100, 4, 1)).U32(8).U32(4).U32(100).U32(500);
    const size_t names = b.Pos();
    b.Str("Beep", 64).Str("Music", 64);
    const size_t wave = b.Pos();
    b.U16(0x0001).U16(0x7fff).U16(0x8000).U16(0xffff); // PCM, big-endian
    b.U32(0xdeadbeef);                                 // fake XMA payload
    const size_t end = b.Pos();
    uint32_t s[10] = {uint32_t(bankData), uint32_t(meta - bankData), uint32_t(meta), uint32_t(names - meta), 0, 0,
                      uint32_t(names), uint32_t(wave - names), uint32_t(wave), uint32_t(end - wave)};
    for (int i = 0; i < 10; ++i) b.Patch32(segs + 4 * i, s[i]);
    return b.v;
}

std::vector<uint8_t> MakeSoundBank() {
    Bytes b;
    b.Tag("KBDS").U16(46).U16(43).U16(0).U32(0).U32(0).U8(3);
    b.U16(1).U16(1).U16(0).U16(2).U8(2).U16(2).U16(0).U16(0);
    const size_t offs = b.Pos();
    for (int i = 0; i < 10; ++i) b.U32(0); // simple, complex, names, ?, variation, transition, wbnames, hash, nameidx, sounds
    b.Str("Synth", 64);
    const size_t wbNames = b.Pos();
    b.Str("Synth", 64).Str("Other", 64);

    // Sound 0: simple, category 2, -6 dB-ish, RPC code 0x40.
    const size_t sound0 = b.Pos();
    b.U8(0x02).U16(2).U8(0x8f).U16(uint16_t(int16_t(-100))).U8(1).U16(0);
    b.U16(1).U8(0); // wave 1 in bank 0
    b.U16(7).U8(1).U32(0x40);
    // Sound 1: complex, one track, play-wave track variation over 2 waves, loop forever.
    const size_t sound1 = b.Pos();
    b.U8(0x01).U16(0).U8(0xb4).U16(0).U8(0).U16(0).U8(1);
    b.U8(0xb4);
    const size_t evtPtr = b.Pos();
    b.U32(0).U16(0).U16(1000);
    const size_t events = b.Pos();
    b.Patch32(evtPtr, uint32_t(events));
    b.U8(1);                                // one event
    b.U32(3 | (250u << 5)).U16(0).U8(0xff); // type 3 at 250 ms
    b.U8(0x0c).U8(255).U16(0).U16(0);       // flags, loop forever, position, angle
    b.U32(2 | (3u << 16) | (0x40u << 16)).U32(0xffffffff); // 2 waves, random no repeats, new wave on loop
    b.U16(0).U8(0).U8(0).U8(255);
    b.U16(1).U8(1).U8(0).U8(255);

    const size_t simple = b.Pos();
    b.U8(0x04).U32(uint32_t(sound0));
    const size_t complex = b.Pos();
    b.U8(0x00).U32(0).U32(0xffffffff).U8(3).U16(100).U16(200).U8(2 << 3);
    const size_t complexCode = complex + 1;
    const size_t variations = b.Pos();
    b.Patch32(complexCode, uint32_t(variations));
    b.U32(2 | (1u << 19)).U16(0).U16(0xffff); // 2 entries, kind sound, ordered
    b.U32(uint32_t(sound0)).U8(0).U8(100);
    b.U32(uint32_t(sound1)).U8(100).U8(255);
    const size_t nameBlob = b.Pos();
    b.CStr("Beep").CStr("Song");
    const size_t nameIdx = b.Pos();
    b.U32(uint32_t(nameBlob)).U16(0xffff).U32(uint32_t(nameBlob + 5)).U16(0xffff);
    uint32_t o[10] = {uint32_t(simple), uint32_t(complex), uint32_t(nameBlob), 0, uint32_t(variations),
                      0xffffffff, uint32_t(wbNames), 0, uint32_t(nameIdx), uint32_t(sound0)};
    for (int i = 0; i < 10; ++i) b.Patch32(offs + 4 * i, o[i]);
    return b.v;
}

std::vector<uint8_t> MakeGlobals() {
    Bytes b;
    b.Tag("FSGX").U16(46).U16(42).U16(0).U32(0).U32(0).U8(7);
    b.U16(2).U16(1).U16(0).U16(0).U16(1).U16(0).U16(0);
    const size_t offs = b.Pos();
    for (int i = 0; i < 11; ++i) b.U32(0);
    const size_t cats = b.Pos();
    b.U8(255).U16(0).U16(0).U8(0).U16(0xffff).U8(0xb4).U8(2);
    b.U8(2).U16(10).U16(20).U8(2 << 3).U16(0).U8(0x5a).U8(3);
    const size_t vars = b.Pos();
    b.U8(5).F32(100).F32(0).F32(100);
    const size_t rpcs = b.Pos();
    b.U16(0).U8(2).U16(0).F32(0).F32(-4000).U8(1).F32(100).F32(0).U8(0);
    const size_t names = b.Pos();
    b.CStr("Global").CStr("Music").CStr("Volume");
    const size_t catIdx = b.Pos();
    b.U32(uint32_t(names)).U16(0xffff).U32(uint32_t(names + 7)).U16(0xffff);
    const size_t varIdx = b.Pos();
    b.U32(uint32_t(names + 13)).U16(0xffff);
    uint32_t o[11] = {uint32_t(cats), uint32_t(vars), 0, uint32_t(catIdx), 0, uint32_t(varIdx), 0, 0, uint32_t(rpcs), 0, 0};
    for (int i = 0; i < 11; ++i) b.Patch32(offs + 4 * i, o[i]);
    return b.v;
}

bool Contains(const std::string& s, const char* what) { return s.find(what) != std::string::npos; }

void TestVolumeByte() {
    CHECK(std::fabs(VolumeByteToDecibels(0xb4) - 0.0f) < 0.1f);
    CHECK(std::fabs(VolumeByteToDecibels(0x5a) - -12.0f) < 0.2f);
    CHECK(VolumeByteToDecibels(0) == -96.0f);
}

void TestWaveBank() {
    auto file = MakeWaveBank();
    WaveBank wb = ParseWaveBank(file);
    CHECK(wb.bigEndian);
    CHECK(wb.name == "Synth");
    CHECK(wb.entries.size() == 2);
    const WaveEntry& pcm = wb.entries[0];
    CHECK(pcm.name == "Beep");
    CHECK(pcm.format.codec == WaveCodec::Pcm && pcm.format.channels == 1 && pcm.format.sampleRate == 22050);
    CHECK(pcm.durationSamples == 4);
    auto samples = audio::WaveDecoder::DecodePcm(pcm, wb.EntryData(pcm), true);
    CHECK(samples.size() == 4 && samples[0] == 1 && samples[1] == 32767 && samples[2] == -32768 && samples[3] == -1);
    auto wav = audio::WaveDecoder::MakePcmWav(1, 22050, samples);
    CHECK(wav.size() == 44 + 8 && std::memcmp(wav.data(), "RIFF", 4) == 0 && std::memcmp(wav.data() + 36, "data", 4) == 0);

    const WaveEntry& xma = wb.entries[1];
    CHECK(xma.format.codec == WaveCodec::Xma && xma.format.channels == 2 && xma.durationSamples == 1000);
    CHECK(xma.loopStart == 100 && xma.loopLength == 500);
    auto riff = audio::WaveDecoder::MakeRiff(xma, wb.EntryData(xma));
    CHECK(riff.size() == 12 + 8 + 52 + 8 + 4);
    CHECK(riff[20] == 0x66 && riff[21] == 0x01); // WAVE_FORMAT_XMA2
    CHECK(riff[36] == 34);                       // cbSize
    CHECK(riff[38] == 1);                        // one stereo stream

    auto json = audio::WaveBankToJson(wb, ".ogg");
    CHECK(Contains(json, "\"file\": \"Synth/001.ogg\""));
    CHECK(Contains(json, "\"source_codec\": \"xma2\""));

    auto bad = file;
    bad[0] = 'X';
    bool threw = false;
    try { ParseWaveBank(bad); } catch (const FormatError&) { threw = true; }
    CHECK(threw);
    threw = false;
    try { ParseWaveBank(std::span<const uint8_t>(file.data(), 60)); } catch (const FormatError&) { threw = true; }
    CHECK(threw);
}

void TestSoundBank() {
    auto file = MakeSoundBank();
    SoundBank sb = ParseSoundBank(file);
    CHECK(sb.name == "Synth");
    CHECK(sb.waveBankNames.size() == 2 && sb.waveBankNames[1] == "Other");
    CHECK(sb.sounds.size() == 2);
    CHECK(sb.cues.size() == 2);
    if (sb.sounds.size() == 2 && sb.cues.size() == 2) {
        const Sound& s0 = sb.sounds[0];
        CHECK(s0.category == 2 && s0.pitchCents == -100 && s0.priority == 1);
        CHECK(s0.rpcCodes.size() == 1 && s0.rpcCodes[0] == 0x40);
        CHECK(s0.tracks.size() == 1 && s0.tracks[0].events[0].waves[0].waveIndex == 1);
        const Sound& s1 = sb.sounds[1];
        CHECK(s1.tracks.size() == 1 && s1.tracks[0].events.size() == 1);
        const Event& e = s1.tracks[0].events[0];
        CHECK(e.type == EventType::PlayWaveTrackVariation);
        CHECK(e.timestampMs == 250 && e.loopCount == 255);
        CHECK(e.variationType == VariationType::RandomNoRepeats && e.newWaveOnLoop);
        CHECK(e.waves.size() == 2 && e.waves[1].waveBank == 1);
        CHECK(sb.cues[0].name == "Beep" && sb.cues[0].sound == 0);
        CHECK(sb.cues[1].name == "Song" && sb.cues[1].variation == 0);
        CHECK(sb.cues[1].instanceLimit == 3 && sb.cues[1].fadeOutMs == 200 && sb.cues[1].maxInstanceBehavior == 2);
        CHECK(sb.variations.size() == 1 && sb.variations[0].entries.size() == 2 && sb.variations[0].entries[1].sound == 1);
    }
    auto json = audio::SoundBankToJson(sb);
    CHECK(Contains(json, "\"variation\": \"random_no_repeats\""));
    CHECK(Contains(json, "\"loop_count\": 255"));
    CHECK(Contains(json, "\"max_instance_behavior\": \"replace_oldest\""));
}

void TestGlobals() {
    auto file = MakeGlobals();
    GlobalSettings gs = ParseGlobalSettings(file);
    CHECK(gs.categories.size() == 2 && gs.categories[1].name == "Music" && gs.categories[1].parent == 0);
    CHECK(gs.categories[0].parent == -1);
    CHECK(std::fabs(gs.categories[1].volumeDb + 12.0f) < 0.2f);
    CHECK(gs.variables.size() == 1 && gs.variables[0].name == "Volume" && gs.variables[0].initialValue == 100.0f);
    CHECK(gs.rpcs.size() == 1 && gs.rpcs[0].points.size() == 2 && gs.rpcs[0].points[0].y == -4000.0f);
    auto json = audio::GlobalSettingsToJson(gs);
    CHECK(Contains(json, "\"curve\": \"fast\""));
    CHECK(Contains(json, "\"cue_instance\": true"));
}

std::vector<uint8_t> Slurp(const std::filesystem::path& p) {
    std::ifstream f(p, std::ios::binary);
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(f), {});
}

void TestRealBanks() {
    const char* pkg = std::getenv("QUARREL_PACKAGE");
    if (!pkg) {
        std::puts("QUARREL_PACKAGE not set: skipping real bank checks");
        return;
    }
    const std::filesystem::path dir = std::filesystem::path(pkg) / "media" / "Audio";
    size_t waves = 0;
    for (const auto& de : std::filesystem::directory_iterator(dir)) {
        auto data = Slurp(de.path());
        const auto ext = de.path().extension();
        if (ext == ".xwb") waves += ParseWaveBank(data).entries.size();
        if (ext == ".xsb") {
            SoundBank sb = ParseSoundBank(data);
            CHECK(!sb.cues.empty());
            for (const Cue& c : sb.cues) CHECK(!c.name.empty() && (c.sound >= 0 || c.variation >= 0));
        }
        if (ext == ".xgs") CHECK(!ParseGlobalSettings(data).categories.empty());
    }
    CHECK(waves > 0);
    std::printf("real banks: %zu waves parsed\n", waves);
}

} // namespace

int main() {
    TestVolumeByte();
    TestWaveBank();
    TestSoundBank();
    TestGlobals();
    TestRealBanks();
    if (g_failures) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failures);
        return 1;
    }
    std::puts("audio import tests passed");
    return 0;
}
