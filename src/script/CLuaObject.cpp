#include "script/CLuaObject.h"

#include "script/CLuaManager.h"

namespace XBJam {
namespace {

bool IsNumber(lua_State* L, int index) { return lua_isnumber(L, index) != 0; }
float ToFloat(lua_State* L, int index) { return static_cast<float>(lua_tonumber(L, index)); }

// lua_tonumber followed by fctiwz (truncation) on the original.
int ToInt(lua_State* L, int index) { return static_cast<int>(lua_tonumber(L, index)); }

// Scripts give angles in degrees; the render node takes radians.
constexpr float kDegreesToRadians = 0.017453292f;

// Logs a usage line and the Lua stack, like every Script.* binding does on
// wrong arguments.
void Usage(lua_State* L, const char* line) {
    if (CLuaManager* manager = CLuaManager::FromState(L)) {
        manager->Log(line);
        manager->DumpStack(L);
    }
}

}  // namespace

CLuaObject::CLuaObject(script::IScriptRenderer& renderer, Type type, script::IScriptRenderer::NodeId node)
    : mRenderer(renderer), mType(type), mNode(node) {}

// 0x82233140
CLuaObject* CLuaObject::CreateSprite(script::IScriptRenderer& renderer, float x, float y, std::string_view texture) {
    auto* object = new CLuaObject(renderer, Type::Sprite, renderer.CreateSprite(texture));
    object->mPosition = {x, y};
    object->ApplyPosition();
    return object;
}

// 0x82233218
CLuaObject* CLuaObject::CreateText(script::IScriptRenderer& renderer, float x, float y, int font, std::string_view text) {
    auto* object = new CLuaObject(renderer, Type::Text, renderer.CreateText(font, text));
    object->mPosition = {x, y};
    object->ApplyPosition();
    return object;
}

// 0x82232e80
CLuaObject::~CLuaObject() { mRenderer.DestroyNode(mNode); }

void CLuaObject::ApplyPosition() { mRenderer.SetPosition(mNode, mPosition.x, mPosition.y); }
void CLuaObject::ApplyScale() { mRenderer.SetScale(mNode, mScale.x, mScale.y); }
void CLuaObject::ApplyOpacity() { mRenderer.SetColour(mNode, 1.0f, 1.0f, 1.0f, mOpacity); }

// 0x82232ed8 CLuaObject::Update
void CLuaObject::Update(float dt) {
    // Each tween: elapsed += dt, clamped to the duration (which then drops to 0
    // so the tween stops), and value = start + delta * elapsed / duration.
    auto advance = [dt](auto& tween) -> float {
        float elapsed = tween.elapsed + dt;
        const float duration = tween.duration;
        if (elapsed >= duration) {
            tween.duration = 0.0f;
            elapsed = duration;
        }
        tween.elapsed = elapsed;
        return elapsed / duration;
    };
    if (mMovePosition.duration != 0.0f) {
        const float t = advance(mMovePosition);
        mPosition = {mMovePosition.start.x + mMovePosition.delta.x * t,
                     mMovePosition.start.y + mMovePosition.delta.y * t};
        ApplyPosition();
    }
    if (mMoveScale.duration != 0.0f) {
        const float t = advance(mMoveScale);
        mScale = {mMoveScale.start.x + mMoveScale.delta.x * t, mMoveScale.start.y + mMoveScale.delta.y * t};
        ApplyScale();
    }
    if (mMoveRotation.duration != 0.0f) {
        const float t = advance(mMoveRotation);
        mRotation = mMoveRotation.start + mMoveRotation.delta * t;
        mRenderer.SetRotation(mNode, mRotation);
    }
    if (mMoveOpacity.duration != 0.0f) {
        const float t = advance(mMoveOpacity);
        mOpacity = mMoveOpacity.start + mMoveOpacity.delta * t;
        ApplyOpacity();
    }
}

// 0x82233388 CLuaObject::SetData
void CLuaObject::SetData(lua_State* L) {
    if (mType == Type::Text) {
        if (lua_gettop(L) == 1 && lua_isstring(L, 1)) {
            mRenderer.SetText(mNode, lua_tostring(L, 1));
            return;
        }
        Usage(L, "setdata for text usage: setdata [handle] [text]");
        return;
    }
    if (lua_gettop(L) == 2 && lua_isstring(L, 1) && IsNumber(L, 2)) {
        const int frame = ToInt(L, 2);
        mRenderer.SetSpriteTexture(mNode, lua_tostring(L, 1), frame);
        return;
    }
    Usage(L, "setdata for sprite usage: setdata [handle] [texture] [frame]");
}

// 0x822334f8 CLuaObject::SetPosition
void CLuaObject::SetPosition(lua_State* L) {
    if (lua_gettop(L) == 2 && IsNumber(L, 1) && IsNumber(L, 2)) {
        mPosition = {ToFloat(L, 1), ToFloat(L, 2)};
        ApplyPosition();
        mMovePosition.duration = 0.0f;
        return;
    }
    Usage(L, "setposition for PointObject usage: setposition [handle] [x] [y]");
}

// 0x82233600 CLuaObject::MovePosition
void CLuaObject::MovePosition(lua_State* L) {
    if (lua_gettop(L) == 3 && IsNumber(L, 1) && IsNumber(L, 2) && IsNumber(L, 3)) {
        const Vec2 target{ToFloat(L, 1), ToFloat(L, 2)};
        mMovePosition.start = mPosition;
        mMovePosition.delta = {target.x - mPosition.x, target.y - mPosition.y};
        mMovePosition.duration = ToFloat(L, 3);
        mMovePosition.elapsed = 0.0f;
        return;
    }
    Usage(L, "moveposition for PointObject usage: moveposition [handle] [x] [y] [time]");
}

// 0x82233778 CLuaObject::SetScale
void CLuaObject::SetScale(lua_State* L) {
    if (lua_gettop(L) == 2 && IsNumber(L, 1) && IsNumber(L, 2)) {
        mScale = {ToFloat(L, 1), ToFloat(L, 2)};
        ApplyScale();
        mMoveScale.duration = 0.0f;
        return;
    }
    Usage(L, "setscale for PointObject usage: setscale [handle] [x] [y]");
}

// 0x82233880 CLuaObject::MoveScale
void CLuaObject::MoveScale(lua_State* L) {
    if (lua_gettop(L) == 3 && IsNumber(L, 1) && IsNumber(L, 2) && IsNumber(L, 3)) {
        const Vec2 target{ToFloat(L, 1), ToFloat(L, 2)};
        mMoveScale.start = mScale;
        mMoveScale.delta = {target.x - mScale.x, target.y - mScale.y};
        mMoveScale.duration = ToFloat(L, 3);
        mMoveScale.elapsed = 0.0f;
        return;
    }
    Usage(L, "movescale for PointObject usage: movescale [handle] [x] [y] [time]");
}

// 0x822339f8 CLuaObject::SetRotation
void CLuaObject::SetRotation(lua_State* L) {
    if (lua_gettop(L) == 1 && IsNumber(L, 1)) {
        mRotation = ToFloat(L, 1) * kDegreesToRadians;
        mRenderer.SetRotation(mNode, mRotation);
        mMoveRotation.duration = 0.0f;
        return;
    }
    Usage(L, "setrotation for PointObject usage: setrotation [handle] [r]");
}

// 0x82233ae0 CLuaObject::MoveRotation
void CLuaObject::MoveRotation(lua_State* L) {
    if (lua_gettop(L) == 2 && IsNumber(L, 1) && IsNumber(L, 2)) {
        mMoveRotation.start = mRotation;
        mMoveRotation.delta = ToFloat(L, 1) * kDegreesToRadians - mRotation;
        mMoveRotation.duration = ToFloat(L, 2);
        mMoveRotation.elapsed = 0.0f;
        return;
    }
    Usage(L, "moverotation for PointObject usage: moverotation [handle] [r] [time]");
}

// 0x82233c08 CLuaObject::SetOpacity
void CLuaObject::SetOpacity(lua_State* L) {
    if (lua_gettop(L) == 1 && IsNumber(L, 1)) {
        mOpacity = ToFloat(L, 1);
        ApplyOpacity();
        mMoveOpacity.duration = 0.0f;
        return;
    }
    Usage(L, "setopacity for PointObject usage: setopacity [handle] [opacity]");
}

// 0x82233d18 CLuaObject::MoveOpacity
void CLuaObject::MoveOpacity(lua_State* L) {
    if (lua_gettop(L) == 2 && IsNumber(L, 1) && IsNumber(L, 2)) {
        mMoveOpacity.start = mOpacity;
        mMoveOpacity.delta = ToFloat(L, 1) - mOpacity;
        mMoveOpacity.duration = ToFloat(L, 2);
        mMoveOpacity.elapsed = 0.0f;
        return;
    }
    Usage(L, "moveopacity for Sprite usage: moveopacity [handle] [opacity] [time]");
}

// 0x82233e28 CLuaObject::SetAnchor
void CLuaObject::SetAnchor(lua_State* L) {
    if (lua_gettop(L) == 1 && IsNumber(L, 1)) {
        mRenderer.SetAnchor(mNode, ToInt(L, 1));
        return;
    }
    Usage(L, "SetAnchor for Object usage: SetAnchor [handle] [anchor]");
}

// 0x82233f00 CLuaObject::SetDepth
void CLuaObject::SetDepth(lua_State* L) {
    if (lua_gettop(L) == 1 && IsNumber(L, 1)) {
        mRenderer.SetDepth(mNode, ToInt(L, 1));
        return;
    }
    Usage(L, "setdepth for Object usage: setdepth [handle] [depth]");
}

}  // namespace XBJam
