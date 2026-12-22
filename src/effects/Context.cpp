#include "effects/Context.h"

#include <utility>

namespace effects {
namespace {
SContext g_context;
bool g_quarrelEffects = true;
} // namespace

void Install(SContext context) { g_context = std::move(context); }
void Uninstall() { g_context = {}; }
bool Installed() { return g_context.renderer && g_context.tree3D && g_context.entities; }
SContext& Context() { return g_context; }

XBJam::CRandom& Random() {
    static XBJam::CRandom random;
    return random;
}

void PlayCue(std::string_view cue) {
    if (g_context.playSound) g_context.playSound(cue);
}

SCamera Camera() { return g_context.camera ? g_context.camera() : SCamera{}; }

XBJam::CTexture* Texture(const char* name) {
    return g_context.renderer ? g_context.renderer->TextureManager().LoadTexture(name) : nullptr;
}

bool QuarrelEffectsRunning() { return g_quarrelEffects; }
void SetQuarrelEffectsRunning(bool running) { g_quarrelEffects = running; }

namespace {
bool g_gameCreated = false;
}
bool GameCreated() { return g_gameCreated; }
void SetGameCreated(bool created) { g_gameCreated = created; }

XBJam::Colour PlayerColour(int owner) {
    static constexpr XBJam::Colour kColours[] = {
        {1, 0, 0, 1}, {0, 0, 1, 1}, {1, 1, 0, 1}, {0, 1, 0, 1}, {1, 1, 1, 1}};
    return kColours[owner >= 0 && owner < 4 ? owner : 4];
}

} // namespace effects
