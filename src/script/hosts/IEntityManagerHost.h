// Generated from the binding inventory (quarrel-game docs/lua-bindings.md).
// Edit freely; keep the original addresses in the comments.

#pragma once

#include "script/ScriptServices.h"

#include <string>
#include <string_view>
#include <vector>

namespace script {

// Engine side of the Lua table "EntityManager" (luaL_Reg at 0x827e3a70, 6 entries, registered by FUN_82162920).
// Implemented by the module that owns the original object; LoggingHosts.h has a stub.
class IEntityManagerHost {
public:
    virtual ~IEntityManagerHost() = default;

    // 0x821637e8 EntityManager.CreateText
    // Creates a world text entity: looks up `textKey` in CGameText (0x8219fc60), constructs a
    // 0x6c-byte text entity (0x8216feb8) at (x, y) with `scale`, `style` and `flag`, sets its state
    // 0x25 and adds it to the entity manager (CGlobals 0x8284b5f4, 0x82163320). Returns the entity
    // handle (pointer).
    virtual int CreateText(float x, float y, std::string_view textKey, float scale, int style, bool flag) = 0;

    // 0x821632d8 EntityManager.DestroyText
    // Removes the text entity from the entity manager (0x82162c40, delete = true).
    virtual void DestroyText(int text) = 0;

    // 0x82162960 EntityManager.TextFadeOut
    // Sets the text entity state to 4 (fade out, 0x8216f080).
    virtual void TextFadeOut(int text) = 0;

    // 0x82162990 EntityManager.TextSetSparkle
    // Turns on the sparkle effect of the text entity (0x8216ef18 with true).
    virtual void TextSetSparkle(int text) = 0;

    // 0x821629c0 EntityManager.MarkTextDestructible
    // Marks the entity so the manager deletes it when it finishes (0x8216b030).
    virtual void MarkTextDestructible(int text) = 0;

    // 0x821629f0 EntityManager.UseSmallFont
    // Entity manager flag +0x45: following text entities use the small font.
    virtual void UseSmallFont(bool small) = 0;
};

}  // namespace script
