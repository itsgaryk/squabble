// Audio engine tests (DECOMP-23). Everything here is synthesised: sine tones,
// hand-written cue tables and settings in the importer's JSON schema. No game
// data is used; RealBanks only runs when SQUABBLE_ASSETS is set.
#include "support/Check.h"

#include "audio/AudioManager.h"
#include "audio/Mixer.h"
#include "audio/MusicManager.h"
#include "audio/SoundBank.h"
#include "audio/WaveData.h"
#include "audio/XactData.h"
#include "audio/XactEngine.h"
#include "engine/File.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

constexpr int kRate = 48000;
constexpr double kPi = 3.14159265358979323846;

std::vector<int16_t> Sine(double hz, double seconds, int rate, double amplitude = 0.5, int channels = 1) {
    const int frames = int(seconds * rate);
    std::vector<int16_t> s(size_t(frames) * size_t(channels));
    for (int i = 0; i < frames; ++i)
        for (int c = 0; c < channels; ++c) s[size_t(i * channels + c)] = int16_t(std::lround(std::sin(2 * kPi * hz * i / rate) * amplitude * 32767));
    return s;
}

audio::WaveHandle Tone(double hz, double seconds, int rate = kRate, double amplitude = 0.5) {
    return audio::WaveData::FromPcm(Sine(hz, seconds, rate, amplitude), 1, rate, "tone");
}

std::vector<float> Render(audio::Mixer& m, double seconds) {
    std::vector<float> out(size_t(seconds * m.OutputRate()) * 2);
    m.Mix(out.data(), int(out.size() / 2));
    return out;
}

// Peak of the left channel over [from, to) seconds.
float Peak(const std::vector<float>& buf, double from = 0, double to = 1e9, int rate = kRate) {
    float p = 0;
    const size_t a = size_t(from * rate), b = std::min(buf.size() / 2, size_t(to * rate));
    for (size_t i = a; i < b; ++i) p = std::max(p, std::fabs(buf[2 * i]));
    return p;
}

// Frequency from rising zero crossings of the left channel.
double Frequency(const std::vector<float>& buf, int rate = kRate) {
    int crossings = 0;
    size_t first = 0, last = 0;
    for (size_t i = 1; i < buf.size() / 2; ++i) {
        if (buf[2 * (i - 1)] < 0 && buf[2 * i] >= 0) {
            if (crossings == 0) first = i;
            last = i;
            ++crossings;
        }
    }
    if (crossings < 2) return 0;
    return double(crossings - 1) * rate / double(last - first);
}

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

// ------------------------------------------------------------------ Mixer

TEST(MixerPlaysToneAtLevelAndFrequency) {
    audio::Mixer m(kRate);
    m.Play(Tone(1000, 0.5), 0, 1.0f);
    auto out = Render(m, 0.25);
    CHECK(Near(Peak(out), 0.5, 0.01));
    CHECK(Near(Frequency(out), 1000, 2));
    // Mono goes to both channels at full level.
    CHECK(Near(out[2 * 1000], out[2 * 1000 + 1], 1e-6));
}

TEST(MixerResamplesAndPitches) {
    audio::Mixer m(kRate);
    m.Play(Tone(1000, 1.0, 22050), 0, 1.0f); // odd source rate, like some XMA waves
    auto out = Render(m, 0.25);
    CHECK(Near(Frequency(out), 1000, 3));

    audio::Mixer up(kRate);
    up.Play(Tone(500, 1.0), 0, 1.0f, 1200.0f); // one octave up
    CHECK(Near(Frequency(Render(up, 0.25)), 1000, 3));

    audio::Mixer down(kRate);
    auto id = down.Play(Tone(1000, 1.0), 0, 1.0f);
    down.SetPitch(id, -1200.0f);
    CHECK(Near(Frequency(Render(down, 0.25)), 500, 2));
}

TEST(MixerLoopsAndEnds) {
    audio::Mixer m(kRate);
    auto id = m.Play(Tone(1000, 0.1), 2); // three plays in all
    auto out = Render(m, 0.25);
    CHECK(m.IsPlaying(id));
    CHECK_EQ(m.LoopsCompleted(id), 2);
    CHECK(Peak(out, 0.2, 0.25) > 0.45f);
    Render(m, 0.1);
    CHECK(!m.IsPlaying(id));
    CHECK_EQ(m.ActiveVoices(), size_t(0));

    audio::Mixer forever(kRate);
    auto f = forever.Play(Tone(1000, 0.05), audio::Mixer::kLoopForever);
    Render(forever, 1.0);
    CHECK(forever.IsPlaying(f));
    CHECK(forever.LoopsCompleted(f) >= 19);
}

TEST(MixerGainRampsAndStopFades) {
    audio::Mixer m(kRate);
    auto id = m.Play(Tone(1000, 2.0), 0, 1.0f);
    Render(m, 0.05);
    m.SetGain(id, 0.25f, 0.1);
    auto out = Render(m, 0.2);
    CHECK(Peak(out, 0.0, 0.01) > 0.4f);  // still near the old level
    CHECK(Near(Peak(out, 0.15, 0.2), 0.125, 0.005)); // 0.5 * 0.25
    m.Stop(id, 0.1f);
    out = Render(m, 0.2);
    CHECK(Peak(out, 0.0, 0.01) > 0.1f);  // fading, not cut
    CHECK(Peak(out, 0.11, 0.2) == 0.0f);
    CHECK(!m.IsPlaying(id));
}

TEST(MixerPauseAndQueue) {
    audio::Mixer m(kRate);
    auto id = m.Play(Tone(1000, 0.1), 0);
    m.Pause(id, true);
    auto out = Render(m, 0.2);
    CHECK(Peak(out) == 0.0f);
    CHECK(m.IsPlaying(id));
    m.Pause(id, false);
    m.Queue(id, Tone(2000, 0.1));
    CHECK(m.HasQueued(id));
    out = Render(m, 0.25);
    std::vector<float> a(out.begin(), out.begin() + 2 * 4800), b(out.begin() + 2 * 4900, out.begin() + 2 * 9500);
    CHECK(Near(Frequency(a), 1000, 5));
    CHECK(Near(Frequency(b), 2000, 10));
    CHECK(!m.IsPlaying(id));
}

TEST(MixerMasterGain) {
    audio::Mixer m(kRate);
    m.Play(Tone(1000, 0.5), 0);
    m.SetMasterGain(0.5f);
    CHECK(Near(Peak(Render(m, 0.1)), 0.25, 0.01));
}

TEST(WaveDataParsesWav) {
    // 16-bit PCM RIFF built in memory.
    auto pcm = Sine(1000, 0.1, 22050, 0.5, 2);
    std::vector<uint8_t> f;
    auto u32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) f.push_back(uint8_t(v >> (8 * i))); };
    auto u16 = [&](uint16_t v) { f.push_back(uint8_t(v)); f.push_back(uint8_t(v >> 8)); };
    auto tag = [&](const char* t) { f.insert(f.end(), t, t + 4); };
    const uint32_t bytes = uint32_t(pcm.size() * 2);
    tag("RIFF"); u32(36 + bytes); tag("WAVE");
    tag("fmt "); u32(16); u16(1); u16(2); u32(22050); u32(22050 * 4); u16(4); u16(16);
    tag("data"); u32(bytes);
    for (int16_t s : pcm) u16(uint16_t(s));
    std::string error;
    auto w = audio::WaveData::FromFile(f, "t", &error);
    CHECK(w != nullptr);
    if (!w) return;
    CHECK_EQ(w->channels, 2);
    CHECK_EQ(w->sampleRate, 22050);
    CHECK_EQ(w->frames, uint64_t(2205));
    CHECK(audio::WaveData::FromFile({1, 2, 3}, "bad", &error) == nullptr);
}

// ------------------------------------------------------------ XACT engine

// Settings like quarrel.xgs: Global <- Default, Global <- Music, a per-cue
// Volume (0..100) that maps linearly to -40..0 dB and a Pitch that maps to
// +-1200 cents.
const char* kGlobals = R"({"format":"squabble-xact-globals","version":1,
 "categories":[{"name":"Global","parent":-1,"volume_db":0,"instance_limit":255},
               {"name":"Default","parent":0,"volume_db":0,"instance_limit":255},
               {"name":"Music","parent":0,"volume_db":-6.0206,"instance_limit":255}],
 "variables":[{"name":"NumCueInstances","cue_instance":true,"read_only":true,"initial":0,"min":0,"max":1024},
              {"name":"Volume","cue_instance":true,"initial":100,"min":0,"max":100},
              {"name":"Pitch","cue_instance":true,"initial":0,"min":-10000,"max":10000},
              {"name":"Master","cue_instance":false,"initial":0,"min":0,"max":1}],
 "rpcs":[{"code":224,"variable":1,"parameter":"volume","points":[{"x":0,"y":-4000,"curve":"linear"},{"x":100,"y":0,"curve":"linear"}]},
         {"code":247,"variable":2,"parameter":"pitch","points":[{"x":-10000,"y":-1200,"curve":"linear"},{"x":10000,"y":1200,"curve":"linear"}]}]})";

std::string PlayWave(int index, int loops = 0, const char* extra = "") {
    return std::string(R"({"type":"play_wave","timestamp_ms":0,"loop_count":)") + std::to_string(loops) +
           R"(,"waves":[{"bank":0,"index":)" + std::to_string(index) + "}]" + extra + "}";
}

std::string SoundJson(int category, const std::string& events, float volumeDb = 0) {
    return R"({"category":)" + std::to_string(category) + R"(,"volume_db":)" + std::to_string(volumeDb) +
           R"(,"pitch_cents":0,"priority":0,"rpcs":[224,247],"tracks":[{"volume_db":0,"events":[)" + events + "]}]}";
}

std::string BankJson() {
    std::string s = R"({"format":"squabble-xact-soundbank","version":1,"name":"Test","wave_banks":["TestWaves"],
 "cues":[{"name":"Tone","sound":0},{"name":"Music","sound":1},{"name":"Short","sound":2},
         {"name":"Var","variation":0},{"name":"Speech","sound":3},{"name":"Limited","sound":2,"instance_limit":1,"max_instance_behavior":"fail"},
         {"name":"Replace","sound":2,"instance_limit":1,"max_instance_behavior":"replace_oldest"},{"name":"Fading","sound":0,"fade_out_ms":100}],
 "variations":[{"type":"ordered","entries":[{"sound":0,"weight_min":0,"weight_max":255},{"sound":2,"weight_min":0,"weight_max":255}]}],
 "sounds":[)";
    s += SoundJson(1, PlayWave(0)) + ",";              // 0: 1 kHz, 1 s
    s += SoundJson(2, PlayWave(1, 255)) + ",";         // 1: 500 Hz looped forever, Music category (-6 dB)
    s += SoundJson(1, PlayWave(2)) + ",";              // 2: 2 kHz, 0.1 s
    // 3: new wave on each of 3 loops, ordered over waves 1 and 2.
    s += SoundJson(1, R"({"type":"play_wave","timestamp_ms":0,"loop_count":3,"new_wave_on_loop":true,"variation":"ordered",
       "waves":[{"bank":0,"index":2,"weight_min":0,"weight_max":255},{"bank":0,"index":0,"weight_min":0,"weight_max":255}]})");
    s += "]}";
    return s;
}

struct EngineFixture {
    audio::Mixer mixer{kRate};
    std::unique_ptr<audio::xact::Engine> engine;
    std::shared_ptr<audio::xact::SoundBank> bank;
    EngineFixture() {
        std::string error;
        auto gs = audio::xact::ParseGlobalSettings(kGlobals, &error);
        CHECK(gs.has_value());
        engine = std::make_unique<audio::xact::Engine>(mixer, *gs);
        auto waves = std::make_shared<audio::xact::WaveBankData>();
        waves->name = "TestWaves";
        waves->waves = {Tone(1000, 1.0), Tone(500, 0.2), Tone(2000, 0.1)};
        engine->AddWaveBank(waves);
        auto data = audio::xact::ParseSoundBank(BankJson(), &error);
        if (!data) std::fprintf(stderr, "bank: %s\n", error.c_str());
        CHECK(data != nullptr);
        bank = engine->CreateSoundBank(data);
    }
    // Advances the engine and the mixer together in 1/60 s frames.
    std::vector<float> Run(double seconds) {
        std::vector<float> all;
        const int frames = int(seconds * 60 + 0.5);
        for (int i = 0; i < frames; ++i) {
            engine->DoWork(1.0 / 60);
            auto chunk = Render(mixer, 1.0 / 60);
            all.insert(all.end(), chunk.begin(), chunk.end());
        }
        return all;
    }
};

TEST(XactParsesTables) {
    EngineFixture f;
    CHECK_EQ(f.bank->GetCueIndex("Music"), uint16_t(1));
    CHECK_EQ(f.bank->GetCueIndex("Nope"), audio::xact::kInvalidCue);
    CHECK_EQ(f.engine->GetCategory("Music"), uint16_t(2));
    std::string error;
    CHECK(audio::xact::ParseSoundBank(R"({"format":"other","version":1})", &error) == nullptr);
    CHECK(!error.empty());
}

TEST(XactRpcCurves) {
    audio::xact::Rpc r;
    r.points = {{0, 0, audio::xact::RpcCurve::Fast}, {1, 1, audio::xact::RpcCurve::Linear}};
    CHECK(Near(r.Evaluate(-1), 0, 1e-6));
    CHECK(Near(r.Evaluate(2), 1, 1e-6));
    CHECK(r.Evaluate(0.5f) > 0.5f); // fast rises early
    r.points[0].curve = audio::xact::RpcCurve::Slow;
    CHECK(r.Evaluate(0.5f) < 0.5f);
    r.points[0].curve = audio::xact::RpcCurve::Linear;
    CHECK(Near(r.Evaluate(0.25f), 0.25, 1e-6));
}

TEST(XactCuePlaysAndFinishes) {
    EngineFixture f;
    auto cue = f.bank->Play(f.bank->GetCueIndex("Short"));
    CHECK(cue != nullptr);
    CHECK_EQ(cue->GetState(), uint32_t(audio::xact::kCuePlaying));
    auto out = f.Run(0.05);
    CHECK(Near(Peak(out, 0.01), 0.5, 0.01));
    std::vector<float> head(out.begin(), out.begin() + 2 * 2000);
    CHECK(Near(Frequency(head), 2000, 10));
    f.Run(0.1);
    CHECK_EQ(cue->GetState(), uint32_t(audio::xact::kCueStopped));
    CHECK_EQ(f.engine->LiveCues(), size_t(0));
}

TEST(XactVolumeAndPitchVariables) {
    EngineFixture f;
    auto cue = f.bank->Play(f.bank->GetCueIndex("Tone"));
    const uint16_t vol = cue->GetVariableIndex("Volume");
    const uint16_t pitch = cue->GetVariableIndex("Pitch");
    CHECK(vol != audio::xact::kInvalidVariable);
    CHECK_EQ(cue->GetVariableIndex("Master"), audio::xact::kInvalidVariable); // global, not per cue
    CHECK(Near(cue->GetVariable(vol), 100, 1e-6));
    cue->SetVariable(vol, 50); // -20 dB
    auto out = f.Run(0.1);
    CHECK(Near(Peak(out, 0.05), 0.05, 0.002));
    cue->SetVariable(vol, 500); // clamped to 100
    CHECK(Near(cue->GetVariable(vol), 100, 1e-6));
    cue->SetVariable(pitch, 10000); // +1200 cents
    out = f.Run(0.1);
    std::vector<float> tail(out.begin() + 2 * 1000, out.end());
    CHECK(Near(Frequency(tail), 2000, 10));
    CHECK(Near(Peak(out, 0.05), 0.5, 0.01));
}

TEST(XactCategoryVolumePauseAndStop) {
    EngineFixture f;
    auto music = f.bank->Play(f.bank->GetCueIndex("Music"));
    auto out = f.Run(0.1);
    CHECK(Near(Peak(out, 0.05), 0.25, 0.01)); // Music category is -6 dB
    f.engine->SetVolume(f.engine->GetCategory("Music"), 0.5f);
    out = f.Run(0.1);
    CHECK(Near(Peak(out, 0.05), 0.125, 0.006));
    f.engine->SetVolume(f.engine->GetCategory("Global"), 0.0f); // parent silences children
    out = f.Run(0.1);
    CHECK(Peak(out, 0.05) < 1e-4f);
    f.engine->SetVolume(f.engine->GetCategory("Global"), 1.0f);
    f.engine->Pause(f.engine->GetCategory("Music"), true);
    out = f.Run(0.1);
    CHECK(Peak(out, 0.02) == 0.0f);
    f.engine->Pause(f.engine->GetCategory("Music"), false);
    out = f.Run(2.0); // looping forever outlives the 0.2 s wave
    CHECK(Peak(out, 1.9) > 0.1f);
    CHECK_EQ(music->GetState(), uint32_t(audio::xact::kCuePlaying));
    f.engine->Stop(f.engine->GetCategory("Global"), audio::xact::kStopImmediate);
    f.Run(0.05);
    CHECK_EQ(music->GetState(), uint32_t(audio::xact::kCueStopped));
}

TEST(XactPlayerVolumeIsNotInherited) {
    EngineFixture f;
    auto music = f.bank->Play(f.bank->GetCueIndex("Music"));
    f.engine->SetPlayerVolume(f.engine->GetCategory("Global"), 0.0f);  // the effects off
    auto out = f.Run(0.1);
    CHECK(Near(Peak(out, 0.05), 0.25, 0.01));
    f.engine->SetPlayerVolume(f.engine->GetCategory("Music"), 0.5f);
    out = f.Run(0.1);
    CHECK(Near(Peak(out, 0.05), 0.125, 0.006));
    f.engine->SetVolume(f.engine->GetCategory("Music"), 0.5f);  // the game's own fades still count
    out = f.Run(0.1);
    CHECK(Near(Peak(out, 0.05), 0.0625, 0.004));
    f.engine->SetPlayerVolume(f.engine->GetCategory("Music"), 0.0f);
    out = f.Run(0.1);
    CHECK(Peak(out, 0.05) < 1e-4f);
    CHECK_EQ(music->GetState(), uint32_t(audio::xact::kCuePlaying));  // silent, but it goes on
}

TEST(XactStopReleaseUsesFadeOut) {
    EngineFixture f;
    auto cue = f.bank->Play(f.bank->GetCueIndex("Fading"));
    f.Run(0.05);
    cue->Stop(audio::xact::kStopRelease);
    CHECK_EQ(cue->GetState(), uint32_t(audio::xact::kCueStopping));
    auto out = f.Run(0.2);
    CHECK(Peak(out, 0.0, 0.03) > 0.1f);
    CHECK(Peak(out, 0.12) == 0.0f);
    CHECK_EQ(cue->GetState(), uint32_t(audio::xact::kCueStopped));

    auto cut = f.bank->Play(f.bank->GetCueIndex("Tone"));
    f.Run(0.05);
    cut->Stop(audio::xact::kStopRelease); // no fade authored: stops at once
    CHECK_EQ(cut->GetState(), uint32_t(audio::xact::kCueStopped));
}

TEST(XactPauseCue) {
    EngineFixture f;
    auto cue = f.bank->Play(f.bank->GetCueIndex("Short"));
    cue->Pause(true);
    CHECK((cue->GetState() & audio::xact::kCuePaused) != 0);
    auto out = f.Run(0.5);
    CHECK(Peak(out) == 0.0f);
    CHECK((cue->GetState() & audio::xact::kCuePlaying) != 0);
    cue->Pause(false);
    out = f.Run(0.05);
    CHECK(Peak(out, 0.01) > 0.4f);
}

TEST(XactVariationTableIsOrdered) {
    EngineFixture f;
    const uint16_t var = f.bank->GetCueIndex("Var");
    auto a = f.bank->Play(var); // sound 0: 1 kHz
    auto out = f.Run(0.05);
    CHECK(Near(Frequency(out), 1000, 10));
    a->Stop(audio::xact::kStopImmediate);
    f.Run(0.02);
    auto b = f.bank->Play(var); // sound 2: 2 kHz
    out = f.Run(0.05);
    CHECK(Near(Frequency(out), 2000, 20));
}

TEST(XactNewWaveOnLoop) {
    EngineFixture f;
    auto cue = f.bank->Play(f.bank->GetCueIndex("Speech"));
    // Ordered over [2 kHz 0.1 s, 1 kHz 1 s]: 2k, 1k, 2k, 1k = 2.2 s then done.
    auto out = f.Run(2.4);
    auto slice = [&](double a, double b) { return std::vector<float>(out.begin() + 2 * size_t(a * kRate), out.begin() + 2 * size_t(b * kRate)); };
    CHECK(Near(Frequency(slice(0.01, 0.09)), 2000, 20));
    CHECK(Near(Frequency(slice(0.2, 1.0)), 1000, 5));
    CHECK(Near(Frequency(slice(1.12, 1.19)), 2000, 20));
    CHECK(Near(Frequency(slice(1.3, 2.1)), 1000, 5));
    CHECK(Peak(out, 2.25) == 0.0f);
    CHECK_EQ(cue->GetState(), uint32_t(audio::xact::kCueStopped));
}

TEST(XactInstanceLimits) {
    EngineFixture f;
    const uint16_t limited = f.bank->GetCueIndex("Limited");
    CHECK(f.bank->Play(limited) != nullptr);
    CHECK(f.bank->Play(limited) == nullptr); // fail
    const uint16_t replace = f.bank->GetCueIndex("Replace");
    auto first = f.bank->Play(replace);
    auto second = f.bank->Play(replace);
    CHECK(second != nullptr);
    CHECK_EQ(first->GetState(), uint32_t(audio::xact::kCueStopped));
    CHECK_EQ(second->GetState(), uint32_t(audio::xact::kCuePlaying));
}

TEST(XactMissingWaveIsSilent) {
    EngineFixture f;
    auto empty = std::make_shared<audio::xact::WaveBankData>();
    empty->name = "TestWaves";
    empty->waves.resize(3); // all null
    f.engine->AddWaveBank(empty);
    auto cue = f.bank->Play(f.bank->GetCueIndex("Tone"));
    CHECK(cue != nullptr);
    f.Run(0.05);
    CHECK_EQ(cue->GetState(), uint32_t(audio::xact::kCueStopped));
}

// ------------------------------------------------------------ CSoundBank

TEST(SoundBankIdsAndLifetime) {
    EngineFixture f;
    XBJam::CSoundBank sb(f.bank);
    CHECK_EQ(sb.PlaySound("Nope"), -1);
    const int a = sb.PlaySound("Short");
    const int b = sb.PlaySound("Tone");
    CHECK_EQ(a, 0);
    CHECK_EQ(b, 1);
    CHECK(sb.RetIsPlaying(a));
    CHECK(sb.RetIsPlaying("Tone"));
    CHECK(Near(sb.RetVolume(b), 100, 1e-6));
    sb.SetVolume(b, 50.0f);
    CHECK(Near(sb.RetVolume(b), 50, 1e-6));
    sb.SetVolume("Tone", 25.0f);
    CHECK(Near(sb.RetVolume(b), 25, 1e-6));
    f.Run(0.2);
    sb.Update(); // "Short" ended: deleted
    CHECK(!sb.RetIsPlaying(a));
    CHECK(!sb.RetIsPlaying("Short"));
    CHECK(sb.RetIsPlaying(b));
    sb.StopSound(b, true); // removed from the list at once
    CHECK(!sb.RetIsPlaying(b));
    CHECK_EQ(sb.RetNumCues(), size_t(0));
    CHECK_EQ(sb.PlaySound("Tone"), 2); // ids keep counting

    sb.StopSound("Tone", false); // release, no fade: stopped
    sb.Update();
    CHECK(!sb.RetIsPlaying("Tone"));

    const int m = sb.PlaySound("Music");
    sb.PauseAll(true);
    auto out = f.Run(0.1);
    CHECK(Peak(out, 0.01) == 0.0f); // after the stopped Tone's 4 ms de-click ramp
    sb.PauseAll(false);
    sb.StopAll(true);
    f.Run(0.02);
    sb.Update();
    CHECK(!sb.RetIsPlaying(m));
}

TEST(SoundBankBlank) {
    XBJam::CSoundBank blank(nullptr);
    CHECK_EQ(blank.PlaySound("Anything"), -1);
    CHECK(!blank.RetIsPlaying(0));
    blank.StopSound(0, true);
    blank.Update();
}

// ---------------------------------------------------------- CMusicManager

TEST(MusicManagerCrossfadeAndAmbience) {
    EngineFixture f;
    XBJam::CSoundBank sb(f.bank);
    CMusicManager music([&] { return &sb; });

    music.PlayMusicNow("Music");
    const int first = music.RetMusicID();
    CHECK(first >= 0);
    CHECK(Near(sb.RetVolume(first), 100, 1e-6));

    music.CrossfadeMusic(1.0f, "Tone");
    const int incoming = music.RetIncomingMusicID();
    CHECK(Near(sb.RetVolume(incoming), 0, 1e-6));
    music.CrossfadeMusic(1.0f, "Tone"); // same name: ignored
    CHECK_EQ(music.RetIncomingMusicID(), incoming);
    for (int i = 0; i < 30; ++i) music.Update(1.0f / 60);
    CHECK(Near(sb.RetVolume(incoming), 50, 1.0));
    CHECK(Near(sb.RetVolume(first), 50, 1.0));
    for (int i = 0; i < 31; ++i) music.Update(1.0f / 60);
    CHECK_EQ(music.RetMusicID(), incoming);
    CHECK_EQ(music.RetIncomingMusicID(), -1);
    CHECK(!sb.RetIsPlaying(first));
    CHECK(Near(sb.RetVolume(incoming), 100, 1e-6));

    music.PlayAmbience(0, "Music");
    const int amb = music.RetAmbienceID(0);
    music.SetAmbienceVolume(0.5f, 0);
    CHECK(Near(sb.RetVolume(amb), 50, 1e-4));
    music.FadeAmbience(0.0f, 0.5f, 0);
    for (int i = 0; i < 15; ++i) music.Update(1.0f / 60);
    CHECK(Near(sb.RetVolume(amb), 25, 1.0));
    for (int i = 0; i < 20; ++i) music.Update(1.0f / 60);
    CHECK(Near(sb.RetVolume(amb), 0, 1e-4));
    music.StopAmbience(0);
    CHECK_EQ(music.RetAmbienceID(0), -1);
    CHECK(!sb.RetIsPlaying(amb));

    music.StopMusic();
    CHECK(music.RetMusicName().empty());
    CHECK(!sb.RetIsPlaying(incoming));
}

// ---------------------------------------------------------- CAudioManager

void WriteFile(const std::filesystem::path& p, const std::string& text) {
    std::filesystem::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << text;
}

std::string Wav(const std::vector<int16_t>& pcm, int rate) {
    std::string f;
    auto u32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) f.push_back(char(v >> (8 * i))); };
    auto u16 = [&](uint16_t v) { f.push_back(char(v)); f.push_back(char(v >> 8)); };
    const uint32_t bytes = uint32_t(pcm.size() * 2);
    f += "RIFF"; u32(36 + bytes); f += "WAVEfmt "; u32(16); u16(1); u16(1); u32(uint32_t(rate)); u32(uint32_t(rate * 2)); u16(2); u16(16);
    f += "data"; u32(bytes);
    for (int16_t s : pcm) u16(uint16_t(s));
    return f;
}

TEST(AudioManagerLoadsImportedBanks) {
    const auto root = std::filesystem::temp_directory_path() / "squabble_audio_test_assets";
    std::filesystem::remove_all(root);
    WriteFile(root / "Audio/quarrel.xgs.json", kGlobals);
    WriteFile(root / "Audio/Test.xsb.json", BankJson());
    WriteFile(root / "Audio/TestWaves.xwb.json", R"({"format":"squabble-xact-wavebank","version":1,"name":"TestWaves","streaming":false,
 "waves":[{"index":0,"name":"a","file":"TestWaves/000.wav"},{"index":1,"name":"b","file":"TestWaves/001.wav"},{"index":2,"name":"c","file":"TestWaves/002.wav"}]})");
    WriteFile(root / "Audio/TestWaves/000.wav", Wav(Sine(1000, 0.3, 24000), 24000));
    WriteFile(root / "Audio/TestWaves/001.wav", Wav(Sine(500, 0.2, 24000), 24000));
    WriteFile(root / "Audio/TestWaves/002.wav", Wav(Sine(2000, 0.1, 24000), 24000));
    XBJam::CFile::SetAssetRoot(root);

    XBJam::CAudioManager::SOptions options;
    options.openDevice = false;
    XBJam::CAudioManager am("Audio/quarrel.xgs", options);
    CHECK(am.RetSettingsLoaded());
    CHECK(am.LoadWaveBank("Audio/TestWaves.xwb", false));
    CHECK(am.LoadWaveBank("Audio/TestWaves.xwb", false)); // already loaded
    CHECK(!am.LoadWaveBank("Audio/Missing.xwb", false));
    XBJam::CSoundBank* sb = am.RetSoundBank("Audio/Test.xsb");
    CHECK(sb != nullptr);
    CHECK(am.RetSoundBank("Audio/Test.xsb") == sb);
    CHECK(am.RetSoundBank("") != sb); // blank bank
    const int id = sb->PlaySound("Tone");
    CHECK(id >= 0);
    // The voice reads the WAV through the mixer: render it directly.
    am.Update(0.0);
    auto out = Render(am.RetMixer(), 0.1);
    CHECK(Near(Frequency(out), 1000, 5));
    for (int i = 0; i < 30; ++i) am.Update(1.0 / 60); // no device: Update consumes the mixer
    CHECK(!sb->RetIsPlaying(id));
    const int m = sb->PlaySound("Music");
    am.PauseAll(true);
    am.Update(0.1);
    CHECK(sb->RetIsPlaying(m));
    am.StopAll();
    am.Update(0.1);
    CHECK(!sb->RetIsPlaying(m));
    XBJam::CFile::SetAssetRoot({});
    std::filesystem::remove_all(root);
}

// A wave is read when it is first played, once, also when its file is missing.
TEST(WavesAreReadOnFirstUse) {
    audio::xact::WaveBankData bank;
    bank.waves.resize(3);
    std::vector<size_t> reads;
    bank.load = [&](size_t i) -> audio::WaveHandle {
        reads.push_back(i);
        return i == 1 ? nullptr : Tone(1000, 0.1);
    };
    CHECK(reads.empty());
    const audio::WaveHandle first = bank.RetWave(2);
    CHECK(first != nullptr);
    CHECK(bank.RetWave(2) == first);
    CHECK(bank.RetWave(1) == nullptr);
    CHECK(bank.RetWave(1) == nullptr);
    CHECK(bank.RetWave(3) == nullptr); // past the end
    CHECK((reads == std::vector<size_t>{2, 1}));
}

TEST(AudioManagerWithoutAssetsIsSilent) {
    const auto root = std::filesystem::temp_directory_path() / "squabble_audio_test_empty";
    std::filesystem::create_directories(root);
    XBJam::CFile::SetAssetRoot(root);
    XBJam::CAudioManager::SOptions options;
    options.openDevice = false;
    XBJam::CAudioManager am("Audio/quarrel.xgs", options);
    CHECK(!am.RetSettingsLoaded());
    XBJam::CSoundBank* sb = am.RetSoundBank("Audio/UI.xsb");
    CHECK_EQ(sb->PlaySound("Anything"), -1);
    am.Update(1.0 / 60);
    XBJam::CFile::SetAssetRoot({});
}

// Real imported banks (skipped unless SQUABBLE_ASSETS is set): loads what the
// game loads and starts every UI cue once.
TEST(RealBanks) {
    const char* assets = std::getenv("SQUABBLE_ASSETS");
    if (!assets || !std::filesystem::exists(std::filesystem::path(assets) / "Audio/UI.xsb.json")) {
        std::puts("skip RealBanks: SQUABBLE_ASSETS not set or not imported");
        return;
    }
    XBJam::CFile::SetAssetRoot(assets);
    XBJam::CAudioManager::SOptions options;
    options.openDevice = false;
    XBJam::CAudioManager am("Audio/quarrel.xgs", options);
    CHECK(am.RetSettingsLoaded());
    for (const char* bank : {"GameAmbience", "Game", "Alien", "Caveman", "GameNatural", "UI", "Pirate", "Valkyrie", "GI",
                             "Highlander", "Loading", "Ninja", "Robot"})
        CHECK(am.LoadWaveBank(std::string("Audio/") + bank + ".xwb", false));
    XBJam::CSoundBank* ui = am.RetSoundBank("Audio/UI.xsb");
    const auto& cues = ui->RetBank()->Data().cues;
    CHECK(cues.size() > 300);
    int started = 0, audible = 0;
    for (const auto& c : cues) {
        const int id = ui->PlaySound(c.name);
        if (id >= 0) ++started;
        am.Update(0.0);
        if (Peak(Render(am.RetMixer(), 0.3)) > 0.001f) ++audible;
        ui->StopSound(id, false);
        am.Update(1.0 / 60);
    }
    std::printf("RealBanks: %d cues, %d started, %d audible in the first 0.3 s\n", int(cues.size()), started, audible);
    CHECK_EQ(started, int(cues.size()));
    CHECK(audible > started * 9 / 10);
    XBJam::CFile::SetAssetRoot({});
}

} // namespace

int main(int argc, char** argv) { return test::RunAll(argc, argv); }
