#include "audio/XactData.h"

#include "engine/data/Json.h"

#include <cmath>

namespace audio::xact {

namespace json = engine::json;

float Rpc::Evaluate(float x) const {
    // Matches XACT's curve shapes as reimplemented by FAudio (zlib licence).
    if (points.empty()) return 0.0f;
    if (x <= points.front().x) return points.front().y;
    if (x >= points.back().x) return points.back().y;
    for (size_t i = 0; i + 1 < points.size(); ++i) {
        const RpcPoint& a = points[i];
        const RpcPoint& b = points[i + 1];
        if (x < a.x || x > b.x) continue;
        const float dy = b.y - a.y;
        const float t = (x - a.x) / (b.x - a.x);
        switch (a.curve) {
        case RpcCurve::Linear: return a.y + dy * t;
        case RpcCurve::Fast: return a.y + dy * (1.0f - std::pow(1.0f - std::pow(t, 1.0f / 1.5f), 1.5f));
        case RpcCurve::Slow: return a.y + dy * (1.0f - std::pow(1.0f - std::pow(t, 1.5f), 1.0f / 1.5f));
        case RpcCurve::SinCos:
            return dy > 0 ? a.y + dy * (1.0f - std::pow(1.0f - std::sqrt(t), 2.0f))
                          : a.y + dy * (1.0f - std::sqrt(1.0f - t * t));
        }
    }
    return points.back().y;
}

const Rpc* GlobalSettings::FindRpc(uint32_t code) const {
    for (const Rpc& r : rpcs)
        if (r.code == code) return &r;
    return nullptr;
}

int GlobalSettings::FindVariable(std::string_view name) const {
    for (size_t i = 0; i < variables.size(); ++i)
        if (variables[i].name == name) return int(i);
    return -1;
}

int GlobalSettings::FindCategory(std::string_view name) const {
    for (size_t i = 0; i < categories.size(); ++i)
        if (categories[i].name == name) return int(i);
    return -1;
}

namespace {

std::optional<json::Value> Load(std::string_view text, const char* format, std::string* error) {
    json::ParseResult r = json::Parse(text);
    if (!r.ok) {
        if (error) *error = r.error;
        return std::nullopt;
    }
    if (r.value["format"].asString() != format) {
        if (error) *error = std::string("expected format ") + format;
        return std::nullopt;
    }
    if (r.value["version"].asInt() != 1) {
        if (error) *error = "unsupported version";
        return std::nullopt;
    }
    return std::move(r.value);
}

InstanceBehavior Behavior(const json::Value& v) {
    const std::string& s = v.asString();
    if (s == "queue") return InstanceBehavior::Queue;
    if (s == "replace_oldest") return InstanceBehavior::ReplaceOldest;
    if (s == "replace_quietest") return InstanceBehavior::ReplaceQuietest;
    if (s == "replace_lowest_priority") return InstanceBehavior::ReplaceLowestPriority;
    return InstanceBehavior::Fail;
}

VariationType ParseVariationType(const json::Value& v) {
    const std::string& s = v.asString();
    if (s == "ordered_from_random") return VariationType::OrderedFromRandom;
    if (s == "random") return VariationType::Random;
    if (s == "random_no_repeats") return VariationType::RandomNoRepeats;
    if (s == "shuffle") return VariationType::Shuffle;
    return VariationType::Ordered;
}

std::vector<uint32_t> Codes(const json::Value& v) {
    std::vector<uint32_t> out;
    for (const json::Value& c : v.items()) out.push_back(uint32_t(c.asNumber()));
    return out;
}

WaveRef ParseWaveRef(const json::Value& v) {
    WaveRef w;
    w.bank = v["bank"].asInt();
    w.index = v["index"].asInt();
    if (v.find("weight_max")) w.weight = v["weight_max"].asInt() - v["weight_min"].asInt();
    return w;
}

Event ParseEvent(const json::Value& v) {
    Event e;
    const std::string& type = v["type"].asString();
    e.timestampMs = uint32_t(v["timestamp_ms"].asNumber());
    e.randomOffsetMs = uint32_t(v["random_offset_ms"].asNumber());
    if (type == "play_wave") {
        e.type = EventType::PlayWave;
        e.loopCount = v["loop_count"].asInt();
        for (const json::Value& w : v["waves"].items()) e.waves.push_back(ParseWaveRef(w));
        e.trackVariation = v.find("variation") != nullptr;
        e.variation = ParseVariationType(v["variation"]);
        e.newWaveOnLoop = v["new_wave_on_loop"].asBool();
        const json::Value& fx = v["effect_variation"];
        if (const json::Value* p = fx.find("pitch_cents")) {
            e.pitchCents = std::make_pair((*p)[0].asFloat(), (*p)[1].asFloat());
            e.pitchAdd = fx["pitch_add"].asBool();
        }
        if (const json::Value* p = fx.find("volume_db")) {
            e.volumeDb = std::make_pair((*p)[0].asFloat(), (*p)[1].asFloat());
            e.volumeAdd = fx["volume_add"].asBool();
        }
    } else if (type == "stop") {
        e.type = EventType::Stop;
        e.stopImmediate = v["immediate"].asBool();
        e.stopCue = v["stop_cue"].asBool();
    } else if (type == "pitch" || type == "volume" || type == "pitch_repeating" || type == "volume_repeating") {
        e.type = type == "pitch" ? EventType::Pitch : type == "volume" ? EventType::Volume
               : type == "pitch_repeating" ? EventType::PitchRepeating : EventType::VolumeRepeating;
        if (const json::Value* r = v.find("ramp")) {
            e.ramp = true;
            e.rampInitial = (*r)["initial"].asFloat();
        } else {
            const json::Value& q = v["equation"];
            e.equationAdd = q["add"].asBool();
            e.equationRandom = q["random"].asBool();
            e.value1 = q["value1"].asFloat();
            e.value2 = q["value2"].asFloat();
        }
    } else {
        e.type = type == "marker_repeating" ? EventType::MarkerRepeating : EventType::Marker;
    }
    return e;
}

} // namespace

std::optional<GlobalSettings> ParseGlobalSettings(std::string_view text, std::string* error) {
    auto root = Load(text, "squabble-xact-globals", error);
    if (!root) return std::nullopt;
    GlobalSettings gs;
    for (const json::Value& c : (*root)["categories"].items()) {
        Category cat;
        cat.name = c["name"].asString();
        cat.parent = c["parent"].asInt(-1);
        cat.volumeDb = c["volume_db"].asFloat();
        cat.instanceLimit = uint8_t(c["instance_limit"].asInt(255));
        cat.behavior = Behavior(c["max_instance_behavior"]);
        cat.fadeInMs = uint16_t(c["fade_in_ms"].asInt());
        cat.fadeOutMs = uint16_t(c["fade_out_ms"].asInt());
        gs.categories.push_back(std::move(cat));
    }
    for (const json::Value& v : (*root)["variables"].items()) {
        Variable var;
        var.name = v["name"].asString();
        var.cueInstance = v["cue_instance"].asBool();
        var.readOnly = v["read_only"].asBool();
        var.initial = v["initial"].asFloat();
        var.min = v["min"].asFloat();
        var.max = v["max"].asFloat();
        gs.variables.push_back(std::move(var));
    }
    for (const json::Value& r : (*root)["rpcs"].items()) {
        Rpc rpc;
        rpc.code = uint32_t(r["code"].asNumber());
        rpc.variable = r["variable"].asInt();
        const std::string& p = r["parameter"].asString();
        rpc.parameter = p == "volume" ? RpcParameter::Volume : p == "pitch" ? RpcParameter::Pitch
                      : p == "reverb_send" ? RpcParameter::ReverbSend : p == "filter_frequency" ? RpcParameter::FilterFrequency
                      : p == "filter_q" ? RpcParameter::FilterQ : RpcParameter::Other;
        for (const json::Value& pt : r["points"].items()) {
            RpcPoint point;
            point.x = pt["x"].asFloat();
            point.y = pt["y"].asFloat();
            const std::string& c = pt["curve"].asString();
            point.curve = c == "fast" ? RpcCurve::Fast : c == "slow" ? RpcCurve::Slow : c == "sincos" ? RpcCurve::SinCos : RpcCurve::Linear;
            rpc.points.push_back(point);
        }
        gs.rpcs.push_back(std::move(rpc));
    }
    return gs;
}

std::shared_ptr<SoundBankData> ParseSoundBank(std::string_view text, std::string* error) {
    auto root = Load(text, "squabble-xact-soundbank", error);
    if (!root) return nullptr;
    auto sb = std::make_shared<SoundBankData>();
    sb->name = (*root)["name"].asString();
    for (const json::Value& w : (*root)["wave_banks"].items()) sb->waveBanks.push_back(w.asString());
    for (const json::Value& c : (*root)["cues"].items()) {
        CueData cue;
        cue.name = c["name"].asString();
        cue.sound = c["sound"].asInt(-1);
        cue.variation = c["variation"].asInt(-1);
        cue.instanceLimit = uint8_t(c["instance_limit"].asInt(255));
        cue.behavior = Behavior(c["max_instance_behavior"]);
        cue.fadeInMs = uint16_t(c["fade_in_ms"].asInt());
        cue.fadeOutMs = uint16_t(c["fade_out_ms"].asInt());
        sb->cueIndex.emplace(cue.name, int(sb->cues.size()));
        sb->cues.push_back(std::move(cue));
    }
    for (const json::Value& v : (*root)["variations"].items()) {
        xact::Variation var;
        var.type = ParseVariationType(v["type"]);
        var.variable = v["variable"].asInt(-1);
        for (const json::Value& e : v["entries"].items()) {
            VariationEntry entry;
            if (const json::Value* w = e.find("wave")) entry.wave = ParseWaveRef(*w);
            entry.sound = e["sound"].asInt(-1);
            entry.weightMin = e["weight_min"].asInt(0);
            entry.weightMax = e["weight_max"].asInt(255);
            entry.variableMin = e["variable_min"].asFloat();
            entry.variableMax = e["variable_max"].asFloat();
            var.entries.push_back(entry);
        }
        sb->variations.push_back(std::move(var));
    }
    for (const json::Value& s : (*root)["sounds"].items()) {
        Sound sound;
        sound.category = s["category"].asInt();
        sound.volumeDb = s["volume_db"].asFloat();
        sound.pitchCents = s["pitch_cents"].asFloat();
        sound.priority = s["priority"].asInt();
        sound.rpcs = Codes(s["rpcs"]);
        for (const json::Value& t : s["tracks"].items()) {
            Track track;
            track.volumeDb = t["volume_db"].asFloat();
            track.rpcs = Codes(t["rpcs"]);
            for (const json::Value& e : t["events"].items()) track.events.push_back(ParseEvent(e));
            sound.tracks.push_back(std::move(track));
        }
        sb->sounds.push_back(std::move(sound));
    }
    for (const CueData& c : sb->cues) {
        if ((c.sound >= 0 && size_t(c.sound) >= sb->sounds.size()) || (c.variation >= 0 && size_t(c.variation) >= sb->variations.size())) {
            if (error) *error = "cue " + c.name + " refers past the end of a table";
            return nullptr;
        }
    }
    return sb;
}

WaveHandle WaveBankData::RetWave(size_t i) {
    if (i >= waves.size()) return nullptr;
    if (!waves[i] && load) {
        tried_.resize(waves.size());
        if (!tried_[i]) {
            tried_[i] = true;
            waves[i] = load(i);
        }
    }
    return waves[i];
}

std::optional<WaveBankFile> ParseWaveBank(std::string_view text, std::string* error) {
    auto root = Load(text, "squabble-xact-wavebank", error);
    if (!root) return std::nullopt;
    WaveBankFile wb;
    wb.name = (*root)["name"].asString();
    for (const json::Value& w : (*root)["waves"].items()) {
        wb.files.push_back(w["file"].asString());
        wb.names.push_back(w["name"].asString());
    }
    return wb;
}

} // namespace audio::xact
