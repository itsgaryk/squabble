#include "XactGlobalSettings.h"

#include "XactReader.h"

namespace squabble::import::xact {

GlobalSettings ParseGlobalSettings(std::span<const uint8_t> file) {
    if (file.size() < 4) throw FormatError("file too small for global settings");
    GlobalSettings gs;
    if (std::memcmp(file.data(), "FSGX", 4) == 0) gs.bigEndian = true;
    else if (std::memcmp(file.data(), "XGSF", 4) == 0) gs.bigEndian = false;
    else throw FormatError("not an XACT global settings file (bad magic)");

    Reader r(file, gs.bigEndian, 4);
    gs.contentVersion = r.U16();
    const uint16_t tool = r.U16();
    if (gs.contentVersion < 45 || tool != 42)
        throw FormatError("global settings version " + std::to_string(gs.contentVersion) + "/" + std::to_string(tool) + " not supported (need XACT 3)");
    r.Skip(2 + 8);
    gs.platform = r.U8();
    const uint16_t categoryCount = r.U16();
    const uint16_t variableCount = r.U16();
    r.Skip(2 + 2); // two unknown blobs
    const uint16_t rpcCount = r.U16();
    r.Skip(2 + 2); // DSP presets and parameters, unused by Quarrel
    const uint32_t categoryOffset = r.U32();
    const uint32_t variableOffset = r.U32();
    r.Skip(4);
    const uint32_t categoryNameIndexOffset = r.U32();
    r.Skip(4);
    const uint32_t variableNameIndexOffset = r.U32();
    r.Skip(4 + 4); // name blobs, reached through the index tables
    const uint32_t rpcOffset = r.U32();

    r.Seek(categoryOffset);
    gs.categories.resize(categoryCount);
    for (Category& c : gs.categories) {
        c.instanceLimit = r.U8();
        c.fadeInMs = r.U16();
        c.fadeOutMs = r.U16();
        c.maxInstanceBehavior = r.U8() >> 3;
        const uint16_t parent = r.U16();
        c.parent = parent == 0xffff ? -1 : parent;
        c.volumeDb = VolumeByteToDecibels(r.U8());
        c.visibility = r.U8();
    }
    r.Seek(variableOffset);
    gs.variables.resize(variableCount);
    for (Variable& v : gs.variables) {
        v.accessibility = r.U8();
        v.initialValue = r.F32();
        v.minValue = r.F32();
        v.maxValue = r.F32();
    }
    r.Seek(rpcOffset);
    gs.rpcs.resize(rpcCount);
    for (Rpc& rpc : gs.rpcs) {
        rpc.code = uint32_t(r.Pos());
        rpc.variable = r.U16();
        const uint8_t points = r.U8();
        rpc.parameter = r.U16();
        rpc.points.resize(points);
        for (RpcPoint& p : rpc.points) {
            p.x = r.F32();
            p.y = r.F32();
            p.curve = r.U8();
        }
    }
    for (size_t i = 0; i < gs.categories.size(); ++i) {
        r.Seek(categoryNameIndexOffset + i * 6);
        gs.categories[i].name = r.CStringAt(r.U32());
    }
    for (size_t i = 0; i < gs.variables.size(); ++i) {
        r.Seek(variableNameIndexOffset + i * 6);
        gs.variables[i].name = r.CStringAt(r.U32());
    }
    return gs;
}

} // namespace squabble::import::xact
