#include "AudioConverter.h"

#include "JsonWriter.h"
#include "XactReader.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <fstream>
#include <mutex>
#include <thread>

namespace squabble::import::audio {
namespace fs = std::filesystem;
using namespace xact;

namespace {

constexpr int kSchemaVersion = 1;

std::vector<uint8_t> ReadFile(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    if (!f) throw FormatError("cannot open " + p.string());
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(f), {});
}

const char* CodecName(WaveCodec c) {
    switch (c) {
    case WaveCodec::Pcm: return "pcm";
    case WaveCodec::Xma: return "xma2";
    case WaveCodec::Adpcm: return "adpcm";
    case WaveCodec::Wma: return "wma";
    }
    return "?";
}

const char* EventName(EventType t) {
    switch (t) {
    case EventType::Stop: return "stop";
    case EventType::PlayWave:
    case EventType::PlayWaveTrackVariation:
    case EventType::PlayWaveEffectVariation:
    case EventType::PlayWaveTrackEffectVariation: return "play_wave";
    case EventType::Pitch: return "pitch";
    case EventType::Volume: return "volume";
    case EventType::Marker: return "marker";
    case EventType::PitchRepeating: return "pitch_repeating";
    case EventType::VolumeRepeating: return "volume_repeating";
    case EventType::MarkerRepeating: return "marker_repeating";
    }
    return "?";
}

const char* BehaviorName(uint8_t b) {
    switch (b) {
    case 0: return "fail";
    case 1: return "queue";
    case 2: return "replace_oldest";
    case 3: return "replace_quietest";
    case 4: return "replace_lowest_priority";
    }
    return "fail";
}

const char* ParameterName(uint16_t p) {
    switch (p) {
    case 0: return "volume";
    case 1: return "pitch";
    case 2: return "reverb_send";
    case 3: return "filter_frequency";
    case 4: return "filter_q";
    }
    return "dsp";
}

const char* CurveName(uint8_t c) {
    switch (c) {
    case 0: return "linear";
    case 1: return "fast";
    case 2: return "slow";
    case 3: return "sincos";
    }
    return "linear";
}

void WriteWaveRef(JsonWriter& j, const WaveRef& w, bool weights) {
    j.BeginObject().Field("bank", unsigned(w.waveBank)).Field("index", unsigned(w.waveIndex));
    if (weights) j.Field("weight_min", unsigned(w.weightMin)).Field("weight_max", unsigned(w.weightMax));
    j.EndObject();
}

void WriteCodes(JsonWriter& j, const char* key, const std::vector<uint32_t>& codes) {
    if (codes.empty()) return;
    j.Key(key).BeginArray();
    for (uint32_t c : codes) j.Value(unsigned(c));
    j.EndArray();
}

void WriteEvent(JsonWriter& j, const Event& e) {
    j.BeginObject();
    j.Field("type", EventName(e.type));
    j.Field("timestamp_ms", unsigned(e.timestampMs));
    if (e.randomOffsetMs) j.Field("random_offset_ms", unsigned(e.randomOffsetMs));
    switch (e.type) {
    case EventType::Stop:
        j.Field("immediate", (e.flags & Event::kStopImmediate) != 0);
        j.Field("stop_cue", (e.flags & Event::kStopCue) != 0);
        break;
    case EventType::PlayWave:
    case EventType::PlayWaveTrackVariation:
    case EventType::PlayWaveEffectVariation:
    case EventType::PlayWaveTrackEffectVariation: {
        j.Field("flags", unsigned(e.flags));
        j.Field("loop_count", unsigned(e.loopCount)); // 255 = forever
        const bool track = e.type == EventType::PlayWaveTrackVariation || e.type == EventType::PlayWaveTrackEffectVariation;
        if (track) {
            j.Field("variation", ToString(e.variationType));
            j.Field("new_wave_on_loop", e.newWaveOnLoop);
        }
        j.Key("waves").BeginArray();
        for (const WaveRef& w : e.waves) WriteWaveRef(j, w, track);
        j.EndArray();
        if (e.hasEffectVariation) {
            j.Key("effect_variation").BeginObject();
            if (e.variationFlags & Event::kVarPitch) {
                j.Key("pitch_cents").BeginArray().Value(int(e.minPitch)).Value(int(e.maxPitch)).EndArray();
                j.Field("pitch_add", (e.variationFlags & Event::kVarPitchAdd) != 0);
                j.Field("pitch_new_on_loop", (e.variationFlags & Event::kVarPitchNewOnLoop) != 0);
            }
            if (e.variationFlags & Event::kVarVolume) {
                j.Key("volume_db").BeginArray().Value(e.minVolumeDb).Value(e.maxVolumeDb).EndArray();
                j.Field("volume_add", (e.variationFlags & Event::kVarVolumeAdd) != 0);
                j.Field("volume_new_on_loop", (e.variationFlags & Event::kVarVolumeNewOnLoop) != 0);
            }
            j.Field("flags", unsigned(e.variationFlags));
            j.EndObject();
        }
        break;
    }
    case EventType::Pitch:
    case EventType::Volume:
    case EventType::PitchRepeating:
    case EventType::VolumeRepeating:
        if (e.valueSettings & 1) {
            j.Key("ramp").BeginObject()
                .Field("initial", e.rampInitialValue)
                .Field("slope", e.rampInitialSlope)
                .Field("slope_delta", e.rampSlopeDelta)
                .Field("duration_ms", unsigned(e.rampDurationMs))
                .EndObject();
        } else {
            j.Key("equation").BeginObject()
                .Field("add", (e.equationFlags & 0x01) != 0)
                .Field("random", (e.equationFlags & 0x08) != 0)
                .Field("value1", e.value1)
                .Field("value2", e.value2)
                .EndObject();
            if (e.type == EventType::PitchRepeating || e.type == EventType::VolumeRepeating)
                j.Field("repeats", unsigned(e.repeats)).Field("frequency_ms", unsigned(e.frequencyMs));
        }
        break;
    case EventType::Marker:
    case EventType::MarkerRepeating:
        j.Field("marker", unsigned(e.marker));
        if (e.type == EventType::MarkerRepeating)
            j.Field("repeats", unsigned(e.repeats)).Field("frequency_ms", unsigned(e.frequencyMs));
        break;
    }
    j.EndObject();
}

std::string WaveFileName(size_t index, const std::string& ext) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%03zu", index);
    return buf + ext;
}

} // namespace

std::string GlobalSettingsToJson(const GlobalSettings& gs) {
    JsonWriter j;
    j.BeginObject();
    j.Field("format", "squabble-xact-globals").Field("version", kSchemaVersion);
    j.Key("categories").BeginArray();
    for (const Category& c : gs.categories) {
        j.BeginObject()
            .Field("name", c.name)
            .Field("parent", c.parent)
            .Field("volume_db", c.volumeDb)
            .Field("instance_limit", unsigned(c.instanceLimit))
            .Field("max_instance_behavior", BehaviorName(c.maxInstanceBehavior))
            .Field("fade_in_ms", unsigned(c.fadeInMs))
            .Field("fade_out_ms", unsigned(c.fadeOutMs))
            .Field("visibility", unsigned(c.visibility))
            .EndObject();
    }
    j.EndArray();
    j.Key("variables").BeginArray();
    for (const Variable& v : gs.variables) {
        j.BeginObject()
            .Field("name", v.name)
            .Field("cue_instance", (v.accessibility & Variable::kCue) != 0)
            .Field("public", (v.accessibility & Variable::kPublic) != 0)
            .Field("read_only", (v.accessibility & Variable::kReadOnly) != 0)
            .Field("reserved", (v.accessibility & Variable::kReserved) != 0)
            .Field("initial", v.initialValue)
            .Field("min", v.minValue)
            .Field("max", v.maxValue)
            .EndObject();
    }
    j.EndArray();
    j.Key("rpcs").BeginArray();
    for (const Rpc& r : gs.rpcs) {
        j.BeginObject()
            .Field("code", unsigned(r.code))
            .Field("variable", unsigned(r.variable))
            .Field("parameter", ParameterName(r.parameter));
        j.Key("points").BeginArray();
        for (const RpcPoint& p : r.points)
            j.BeginObject().Field("x", p.x).Field("y", p.y).Field("curve", CurveName(p.curve)).EndObject();
        j.EndArray();
        j.EndObject();
    }
    j.EndArray();
    j.EndObject();
    return j.Str() + "\n";
}

std::string SoundBankToJson(const SoundBank& sb) {
    JsonWriter j;
    j.BeginObject();
    j.Field("format", "squabble-xact-soundbank").Field("version", kSchemaVersion);
    j.Field("name", sb.name);
    j.Key("wave_banks").BeginArray();
    for (const std::string& n : sb.waveBankNames) j.Value(n);
    j.EndArray();
    j.Key("cues").BeginArray();
    for (const Cue& c : sb.cues) {
        j.BeginObject().Field("name", c.name);
        if (c.sound >= 0) j.Field("sound", c.sound);
        if (c.variation >= 0) j.Field("variation", c.variation);
        j.Field("instance_limit", unsigned(c.instanceLimit))
            .Field("max_instance_behavior", BehaviorName(c.maxInstanceBehavior))
            .Field("fade_in_ms", unsigned(c.fadeInMs))
            .Field("fade_out_ms", unsigned(c.fadeOutMs))
            .EndObject();
    }
    j.EndArray();
    j.Key("variations").BeginArray();
    for (const VariationTable& v : sb.variations) {
        j.BeginObject();
        j.Field("type", ToString(v.type));
        if (v.kind == VariationTable::Kind::Interactive) j.Field("variable", int(v.variable));
        j.Key("entries").BeginArray();
        for (const VariationEntry& e : v.entries) {
            j.BeginObject();
            if (e.wave) {
                j.Key("wave");
                WriteWaveRef(j, *e.wave, false);
            }
            if (e.sound >= 0) j.Field("sound", e.sound);
            if (v.kind == VariationTable::Kind::Interactive)
                j.Field("variable_min", e.variableMin).Field("variable_max", e.variableMax).Field("linger", unsigned(e.linger));
            else
                j.Field("weight_min", unsigned(e.weightMin)).Field("weight_max", unsigned(e.weightMax));
            j.EndObject();
        }
        j.EndArray();
        j.EndObject();
    }
    j.EndArray();
    j.Key("sounds").BeginArray();
    for (const Sound& s : sb.sounds) {
        j.BeginObject()
            .Field("category", unsigned(s.category))
            .Field("volume_db", s.volumeDb)
            .Field("pitch_cents", int(s.pitchCents))
            .Field("priority", unsigned(s.priority));
        WriteCodes(j, "rpcs", s.rpcCodes);
        WriteCodes(j, "dsp", s.dspCodes);
        j.Key("tracks").BeginArray();
        for (const Track& t : s.tracks) {
            j.BeginObject().Field("volume_db", t.volumeDb);
            WriteCodes(j, "rpcs", t.rpcCodes);
            j.Key("events").BeginArray();
            for (const Event& e : t.events) WriteEvent(j, e);
            j.EndArray();
            j.EndObject();
        }
        j.EndArray();
        j.EndObject();
    }
    j.EndArray();
    j.EndObject();
    return j.Str() + "\n";
}

std::string WaveBankToJson(const WaveBank& wb, const std::string& extension) {
    JsonWriter j;
    j.BeginObject();
    j.Field("format", "squabble-xact-wavebank").Field("version", kSchemaVersion);
    j.Field("name", wb.name);
    j.Field("streaming", (wb.flags & WaveBank::kFlagStreaming) != 0);
    j.Key("waves").BeginArray();
    for (size_t i = 0; i < wb.entries.size(); ++i) {
        const WaveEntry& e = wb.entries[i];
        j.BeginObject()
            .Field("index", unsigned(i))
            .Field("name", e.name)
            .Field("file", wb.name + "/" + WaveFileName(i, extension))
            .Field("source_codec", CodecName(e.format.codec))
            .Field("channels", e.format.channels)
            .Field("sample_rate", e.format.sampleRate)
            .Field("samples", e.durationSamples)
            .Field("loop_start", e.loopStart)
            .Field("loop_length", e.loopLength)
            .EndObject();
    }
    j.EndArray();
    j.EndObject();
    return j.Str() + "\n";
}

namespace {
std::string Lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return s;
}
std::span<const uint8_t> AsBytes(const std::string& s) {
    return {reinterpret_cast<const uint8_t*>(s.data()), s.size()};
}
} // namespace

bool ConvertAudioFile(const std::string& fileName, std::span<const uint8_t> data, const OutputSink& sink,
                      const WaveDecoder* decoder, unsigned threads, const fs::path& scratchDir,
                      const std::function<void(const std::string&)>& log, ConvertStats& st,
                      const std::function<bool(double)>& progress) {
    const fs::path name(fileName);
    const std::string ext = Lower(name.extension().string());
    const std::string json = "Audio/" + fileName + ".json";
    try {
        if (ext == ".xgs") {
            return sink(json, AsBytes(GlobalSettingsToJson(ParseGlobalSettings(data))));
        }
        if (ext == ".xsb") {
            SoundBank sb = ParseSoundBank(data);
            st.soundBanks++;
            st.cues += unsigned(sb.cues.size());
            log("audio: " + fileName + ": " + std::to_string(sb.cues.size()) + " cues, " + std::to_string(sb.sounds.size()) + " sounds");
            return sink(json, AsBytes(SoundBankToJson(sb)));
        }
        if (ext != ".xwb") return false;
        WaveBank wb = ParseWaveBank(data);
        if (wb.name.empty()) wb.name = name.stem().string();
        const std::string extOut = decoder ? decoder->Extension() : ".ogg";
        st.waveBanks++;
        if (!sink(json, AsBytes(WaveBankToJson(wb, extOut)))) return false;
        if (!decoder) return true;

        std::error_code ec;
        fs::create_directories(scratchDir, ec);
        std::atomic<size_t> next{0};
        size_t finished = 0;
        std::mutex mutex;
        if (!threads) threads = std::max(1u, std::thread::hardware_concurrency());
        auto worker = [&](unsigned id) {
            const fs::path tmpIn = scratchDir / (wb.name + "_" + std::to_string(id));
            fs::path tmpOut = tmpIn;
            tmpOut += std::string(".out") + extOut;
            for (size_t i; (i = next++) < wb.entries.size();) {
                const WaveEntry& e = wb.entries[i];
                std::string err;
                bool ok = decoder->Convert(e, wb.EntryData(e), tmpOut, tmpIn, &err);
                std::vector<uint8_t> bytes;
                if (ok) {
                    std::ifstream f(tmpOut, std::ios::binary);
                    bytes.assign(std::istreambuf_iterator<char>(f), {});
                    ok = !bytes.empty();
                    if (!ok) err = "decoder wrote no data";
                }
                std::lock_guard lock(mutex);
                // Cancelled: leave nothing for the other threads.
                if (progress && !progress(double(++finished) / double(wb.entries.size()))) next = wb.entries.size();
                if (ok) ok = sink("Audio/" + wb.name + "/" + WaveFileName(i, extOut), bytes);
                if (ok) {
                    st.waves++;
                } else {
                    st.failures++;
                    log("audio: " + wb.name + "[" + std::to_string(i) + "] " + e.name + ": " + (err.empty() ? "write failed" : err));
                }
            }
            fs::remove(tmpOut, ec);
        };
#ifdef __EMSCRIPTEN__
        worker(0);  // no threads there
#else
        std::vector<std::thread> pool;
        for (unsigned t = 0; t < threads; ++t) pool.emplace_back(worker, t);
        for (auto& t : pool) t.join();
#endif
        log("audio: " + fileName + ": " + std::to_string(wb.entries.size()) + " waves");
        return true;
    } catch (const std::exception& ex) {
        log("audio: " + fileName + ": " + ex.what());
        return false;
    }
}

bool ConvertXactAudio(const fs::path& audioDir, const fs::path& outRoot, const ConvertOptions& options, ConvertStats* stats) {
    ConvertStats local;
    ConvertStats& st = stats ? *stats : local;
    const auto& log = options.log;
    std::error_code ec;
    if (!fs::is_directory(audioDir)) {
        log("audio: folder not found: " + audioDir.string());
        return false;
    }
    const fs::path scratchDir = outRoot / ".import-tmp" / "audio";
    WaveDecoder decoder(options.decoder);
    if (!options.skipWaves) {
        std::string msg;
        if (!decoder.Probe(scratchDir, &msg)) {
            log("audio: cannot decode XMA: " + msg + ". Install FFmpeg (ffmpeg on PATH) or pass its path.");
            return false;
        }
        log("audio: " + msg);
    }
    OutputSink sink = [&](const std::string& rel, std::span<const uint8_t> bytes) {
        const fs::path p = outRoot / fs::path(rel);
        fs::create_directories(p.parent_path(), ec);
        std::ofstream f(p, std::ios::binary);
        f.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
        return bool(f);
    };
    std::vector<fs::path> files;
    for (const auto& de : fs::directory_iterator(audioDir)) files.push_back(de.path());
    std::sort(files.begin(), files.end());
    bool ok = true;
    for (const fs::path& p : files) {
        const std::string ext = Lower(p.extension().string());
        if (ext != ".xgs" && ext != ".xsb" && ext != ".xwb") continue;
        try {
            auto data = ReadFile(p);
            ok &= ConvertAudioFile(p.filename().string(), data, sink, options.skipWaves ? nullptr : &decoder,
                                   options.threads, scratchDir, log, st);
        } catch (const std::exception& ex) {
            log("audio: " + p.filename().string() + ": " + ex.what());
            ok = false;
        }
    }
    fs::remove_all(scratchDir, ec);
    fs::remove(scratchDir.parent_path(), ec); // only if empty
    return ok && st.failures == 0;
}

} // namespace squabble::import::audio
