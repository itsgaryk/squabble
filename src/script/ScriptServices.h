// Services the XBJam Lua host needs from the rest of the engine.
//
// The original CLuaManager reached these through globals (the render manager,
// the file system, the sound bank attached with CLuaManager+0x34). Squabble
// passes them in explicitly so the script module builds and tests on its own.
#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace script {

// Loads script files. Paths are the ones the game uses ("XBJam/init.lua",
// "Scripts/gameinit.lua"), relative to the imported media folder.
class IScriptFileSystem {
public:
    virtual ~IScriptFileSystem() = default;
    virtual std::optional<std::string> ReadFile(std::string_view path) = 0;
};

// Reads scripts from a folder on disk (the imported asset folder).
// Lookups fall back to a case-insensitive match because the Xbox file system
// is case-insensitive and the scripts rely on it (gameinit.lua requires
// "Scripts/LetterScores.lua", the file is letterscores.lua).
class FolderFileSystem final : public IScriptFileSystem {
public:
    explicit FolderFileSystem(std::filesystem::path root);
    std::optional<std::string> ReadFile(std::string_view path) override;

private:
    std::filesystem::path mRoot;
};

// The 2D render tree scripts draw into (XBJam::CRenderManager::RetScriptRenderTree).
// Node ids are chosen by the implementation; 0 or more.
class IScriptRenderer {
public:
    using NodeId = int;
    virtual ~IScriptRenderer() = default;
    virtual int CreateBitmapFont(std::string_view textureName, float size) = 0;
    virtual NodeId CreateSprite(std::string_view textureName) = 0;
    virtual NodeId CreateText(int font, std::string_view utf8Text) = 0;
    virtual void DestroyNode(NodeId node) = 0;
    virtual void SetSpriteTexture(NodeId node, std::string_view textureName, int frame) = 0;
    virtual void SetText(NodeId node, std::string_view utf8Text) = 0;
    virtual void SetPosition(NodeId node, float x, float y) = 0;
    virtual void SetScale(NodeId node, float x, float y) = 0;
    virtual void SetRotation(NodeId node, float radians) = 0;
    virtual void SetColour(NodeId node, float r, float g, float b, float a) = 0;
    virtual void SetAnchor(NodeId node, int anchor) = 0;
    virtual void SetDepth(NodeId node, int depth) = 0;
};

// The sound bank the Lua manager plays Script.PlaySound cues on.
class IScriptAudio {
public:
    virtual ~IScriptAudio() = default;
    virtual void PlayCue(std::string_view cueName) = 0;
};

// Receives the "Lua" log category: print(), script errors, usage messages.
using LogSink = std::function<void(std::string_view line)>;

// Value read from the Lua stack by the streaming data loaders (key, value).
struct ScriptValue {
    bool isString = false;
    double number = 0.0;
    std::string text;
};

}  // namespace script
