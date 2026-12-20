// XBJam::CLuaObject: a 2D sprite or text that a Lua thread created with
// Script.CreateSprite / Script.CreateText, with simple linear tweens.
// Reconstructed from ..\Source\Lua\CLuaObject.cpp (0x82232e00-0x82233f80).
#pragma once

#include "script/Lua.h"
#include "script/ScriptServices.h"

#include <string_view>

namespace XBJam {

class CLuaObject {
public:
    enum class Type { Sprite = 0, Text = 1 };

    // 0x82233140 (sprite) and 0x82233218 (text): create the render node in the
    // script render tree at (x, y).
    static CLuaObject* CreateSprite(script::IScriptRenderer& renderer, float x, float y, std::string_view texture);
    static CLuaObject* CreateText(script::IScriptRenderer& renderer, float x, float y, int font, std::string_view text);
    ~CLuaObject();  // 0x82232e80

    CLuaObject(const CLuaObject&) = delete;
    CLuaObject& operator=(const CLuaObject&) = delete;

    Type RetType() const { return mType; }
    script::IScriptRenderer::NodeId RetNode() const { return mNode; }

    // 0x82232ed8: advance the running tweens by dt seconds.
    void Update(float dt);

    // The Script.* methods. Each reads its arguments from L, where the object
    // handle has already been removed (see CLuaThread::RetObject).
    void SetData(lua_State* L);       // 0x82233388
    void SetPosition(lua_State* L);   // 0x822334f8
    void MovePosition(lua_State* L);  // 0x82233600
    void SetScale(lua_State* L);      // 0x82233778
    void MoveScale(lua_State* L);     // 0x82233880
    void SetRotation(lua_State* L);   // 0x822339f8
    void MoveRotation(lua_State* L);  // 0x82233ae0
    void SetOpacity(lua_State* L);    // 0x82233c08
    void MoveOpacity(lua_State* L);   // 0x82233d18
    void SetAnchor(lua_State* L);     // 0x82233e28
    void SetDepth(lua_State* L);      // 0x82233f00

    struct Vec2 {
        float x = 0.0f;
        float y = 0.0f;
    };
    // Current values (the original read them back from the render node).
    Vec2 RetPosition() const { return mPosition; }
    Vec2 RetScale() const { return mScale; }
    float RetRotation() const { return mRotation; }  // radians
    float RetOpacity() const { return mOpacity; }

private:
    CLuaObject(script::IScriptRenderer& renderer, Type type, script::IScriptRenderer::NodeId node);

    // One linear tween: value = start + delta * (elapsed / duration).
    // A duration of 0 means "not moving" (layout +0x08..+0x58 in the original).
    template <class T>
    struct Tween {
        T start{};
        T delta{};
        float duration = 0.0f;
        float elapsed = 0.0f;
    };

    void ApplyPosition();
    void ApplyScale();
    void ApplyOpacity();

    script::IScriptRenderer& mRenderer;
    Type mType;
    script::IScriptRenderer::NodeId mNode;
    Vec2 mPosition;
    Vec2 mScale{1.0f, 1.0f};
    float mRotation = 0.0f;
    float mOpacity = 1.0f;
    Tween<Vec2> mMovePosition;
    Tween<Vec2> mMoveScale;
    Tween<float> mMoveRotation;
    Tween<float> mMoveOpacity;
};

}  // namespace XBJam
