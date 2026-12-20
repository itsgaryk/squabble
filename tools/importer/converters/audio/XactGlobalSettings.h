#pragma once
// XACT 3 global settings (.xgs) reader: categories, variables and RPC curves.
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace squabble::import::xact {

struct Category {
    std::string name;
    uint8_t instanceLimit = 255;
    uint16_t fadeInMs = 0, fadeOutMs = 0;
    uint8_t maxInstanceBehavior = 0;
    int32_t parent = -1;
    float volumeDb = 0;
    uint8_t visibility = 0;
};

struct Variable {
    static constexpr uint8_t kPublic = 0x01;
    static constexpr uint8_t kReadOnly = 0x02;
    static constexpr uint8_t kCue = 0x04;     // per cue instance; otherwise global
    static constexpr uint8_t kReserved = 0x08;
    std::string name;
    uint8_t accessibility = 0;
    float initialValue = 0, minValue = 0, maxValue = 0;
};

struct RpcPoint {
    float x = 0, y = 0;
    uint8_t curve = 0; // 0 linear, 1 fast, 2 slow, 3 sin/cos
};

struct Rpc {
    uint32_t code = 0;     // file offset; sounds refer to RPCs by it
    uint16_t variable = 0;
    uint16_t parameter = 0; // 0 volume (dB*100), 1 pitch (cents), 2 reverb send, 3 filter freq, 4 filter Q
    std::vector<RpcPoint> points;
};

struct GlobalSettings {
    bool bigEndian = true;
    uint16_t contentVersion = 0;
    uint8_t platform = 0; // 3 Windows, 7 Xbox 360
    std::vector<Category> categories;
    std::vector<Variable> variables;
    std::vector<Rpc> rpcs;
};

GlobalSettings ParseGlobalSettings(std::span<const uint8_t> file);

} // namespace squabble::import::xact
