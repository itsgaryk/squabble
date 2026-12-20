#pragma once
// GLSL sources for every ETechnique. Written for GLSL ES 3.00; the device
// prepends "#version 300 es" (GLES / WebGL 2) or "#version 330 core" (desktop).
// They reproduce the look of XBJam's Default.fx, GlowBlur.fx, Post.fx and the
// game's TestShaders.fx techniques but are not translations of that HLSL.
#include "render/RenderDevice.h"

namespace XBJam::gles3 {

struct TechniqueSource {
    const char* vertex;   // body without #version
    const char* fragment; // body without #version
};

TechniqueSource GetTechniqueSource(ETechnique t);

// Attribute locations bound before linking.
enum AttribLocation : unsigned {
    kAttribPosition = 0,
    kAttribNormal = 1,
    kAttribColour = 2,
    kAttribUV0 = 3,
    kAttribUV1 = 4,
};

} // namespace XBJam::gles3
