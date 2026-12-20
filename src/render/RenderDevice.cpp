#include "render/RenderDevice.h"

namespace XBJam {

size_t VertexStride(EVertexFormat f) {
    switch (f) {
    case EVertexFormat::Position: return 12;
    case EVertexFormat::PositionTex: return 20;
    case EVertexFormat::PositionTex2: return 28;
    case EVertexFormat::PositionColourTex: return 24;
    case EVertexFormat::PositionNormalTex: return 32;
    case EVertexFormat::PositionNormalTex2: return 40;
    case EVertexFormat::Particle: return 24;
    default: return 0;
    }
}

namespace {
const char* const kTechniqueNames[] = {
    "DefaultNonTextured", "DefaultTextured", "DefaultTexturedFog", "DefaultTexturedLit",
    "DefaultCameraTextureCopy", "DefaultCameraRemoteTextureCopy", "DefaultShadowNonTextured",
    "DefaultShadowTextured", "DefaultShadowTexturedLit", "DefaultShadowTexturedLit2Tex",
    "DefaultShadowMap", "DefaultShadowMapAlphaTest", "DefaultVideo", "DefaultParticle",
    "DefaultParticle2D", "DefaultGlowAndBlur", "DefaultGlowAndBlurAlphaTest",
    "DefaultPostApplyGlow", "DefaultPostCalcBlurEffect", "DefaultPostScaledEffect",
    "DefaultPostEffect", "DefaultPostCopy", "HorizontalDepthVariance", "VerticalDepthVariance",
    "WobbleVertex2D", "WobbleVertex3D", "WobblePixel", "DefaultTexturedZBias", "StencilTextured",
    "CameraStencilTextured", "CameraRemoteStencilTextured", "PieSlice",
};
static_assert(sizeof(kTechniqueNames) / sizeof(kTechniqueNames[0]) == size_t(ETechnique::Count));
} // namespace

const char* TechniqueName(ETechnique t) {
    size_t i = size_t(t);
    return i < size_t(ETechnique::Count) ? kTechniqueNames[i] : "?";
}

bool TechniqueFromName(const std::string& name, ETechnique* out) {
    for (size_t i = 0; i < size_t(ETechnique::Count); ++i) {
        if (name == kTechniqueNames[i]) {
            if (out) *out = ETechnique(i);
            return true;
        }
    }
    return false;
}

} // namespace XBJam
