#include "render/gles3/GLES3Device.h"

#include <SDL3/SDL_log.h>

#include <string>
#include <vector>

#include "platform/Platform.h"
#include "render/RenderManager.h"
#include "render/gles3/Shaders.h"

namespace XBJam {

std::unique_ptr<IRenderDevice> CreateGLES3Device() {
    platform::GLContextInfo info;
    if (!platform::CreateGLContext(&info)) return nullptr;
    auto dev = std::make_unique<gles3::GLES3Device>(&platform::GLGetProcAddress, info.es, &platform::GLSwapWindow);
    if (!dev->RetIsValid()) return nullptr;
    return dev;
}

namespace gles3 {

GLES3Device::GLES3Device(void* (*getProc)(const char*), bool es, void (*swap)()) : mbES(es), mSwap(swap) {
    if (const char* missing = gl.Load(getProc)) {
        SDL_Log("GLES3Device: missing GL entry point %s", missing);
        return;
    }
    SDL_Log("GLES3Device: %s / %s / %s", reinterpret_cast<const char*>(gl.glGetString(GL_VENDOR)),
            reinterpret_cast<const char*>(gl.glGetString(GL_RENDERER)),
            reinterpret_cast<const char*>(gl.glGetString(GL_VERSION)));
    gl.glGenVertexArrays(1, &mVao);
    gl.glBindVertexArray(mVao);
    gl.glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    mbValid = true;
}

GLES3Device::~GLES3Device() {
    if (!mbValid) return;
    for (auto& [h, t] : mTargets) {
        gl.glDeleteFramebuffers(1, &t.fbo);
        if (t.depth) gl.glDeleteRenderbuffers(1, &t.depth);
    }
    for (auto& [h, t] : mTextures) gl.glDeleteTextures(1, &t.id);
    for (auto& [h, b] : mBuffers) gl.glDeleteBuffers(1, &b.id);
    for (auto& p : mPrograms)
        if (p.id) gl.glDeleteProgram(p.id);
    gl.glDeleteVertexArrays(1, &mVao);
}

void GLES3Device::BeginFrame(int w, int h) {
    miDrawableWidth = w;
    miDrawableHeight = h;
    mBackBufferViewport = ComputeLetterbox(w, h);
    SetRenderTarget(0);
}

void GLES3Device::EndFrame() {
    if (mSwap) mSwap();
}

// ---- Textures ---------------------------------------------------------------
TextureHandle GLES3Device::CreateTexture(const TextureDesc& desc, const void* rgba) {
    Texture t;
    t.desc = desc;
    gl.glGenTextures(1, &t.id);
    gl.glBindTexture(GL_TEXTURE_2D, t.id);
    GLint ifmt = GL_RGBA8;
    GLenum fmt = GL_RGBA, type = GL_UNSIGNED_BYTE;
    if (desc.format == ETextureFormat::RG16F) { ifmt = GL_RG16F; fmt = GL_RG; type = GL_HALF_FLOAT; rgba = nullptr; }
    gl.glTexImage2D(GL_TEXTURE_2D, 0, ifmt, desc.width, desc.height, 0, fmt, type, rgba);
    GLint minF = desc.filter == ETextureFilter::Point ? GL_NEAREST
                 : desc.filter == ETextureFilter::LinearMipmap ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR;
    GLint magF = desc.filter == ETextureFilter::Point ? GL_NEAREST : GL_LINEAR;
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minF);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, magF);
    GLint wrap = desc.wrap == ETextureWrap::Repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE;
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    if (desc.filter == ETextureFilter::LinearMipmap && rgba) gl.glGenerateMipmap(GL_TEXTURE_2D);
    TextureHandle h = mNextHandle++;
    mTextures[h] = t;
    return h;
}

void GLES3Device::UpdateTexture(TextureHandle tex, int x, int y, int w, int h, const void* rgba) {
    auto it = mTextures.find(tex);
    if (it == mTextures.end()) return;
    gl.glBindTexture(GL_TEXTURE_2D, it->second.id);
    gl.glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    if (it->second.desc.filter == ETextureFilter::LinearMipmap) gl.glGenerateMipmap(GL_TEXTURE_2D);
}

void GLES3Device::DestroyTexture(TextureHandle tex) {
    auto it = mTextures.find(tex);
    if (it == mTextures.end()) return;
    gl.glDeleteTextures(1, &it->second.id);
    mTextures.erase(it);
}

// ---- Buffers ----------------------------------------------------------------
BufferHandle GLES3Device::CreateVertexBuffer(size_t bytes, bool dynamic) {
    Buffer b{0, GL_ARRAY_BUFFER, bytes, dynamic};
    gl.glGenBuffers(1, &b.id);
    gl.glBindBuffer(b.target, b.id);
    gl.glBufferData(b.target, GLsizeiptr(bytes), nullptr, dynamic ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW);
    BufferHandle h = mNextHandle++;
    mBuffers[h] = b;
    return h;
}

BufferHandle GLES3Device::CreateIndexBuffer(size_t bytes, bool dynamic) {
    Buffer b{0, GL_ELEMENT_ARRAY_BUFFER, bytes, dynamic};
    gl.glGenBuffers(1, &b.id);
    gl.glBindVertexArray(mVao);
    gl.glBindBuffer(b.target, b.id);
    gl.glBufferData(b.target, GLsizeiptr(bytes), nullptr, dynamic ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW);
    BufferHandle h = mNextHandle++;
    mBuffers[h] = b;
    return h;
}

void GLES3Device::UpdateBuffer(BufferHandle buf, size_t offset, size_t bytes, const void* data) {
    auto it = mBuffers.find(buf);
    if (it == mBuffers.end() || bytes == 0) return;
    Buffer& b = it->second;
    gl.glBindVertexArray(mVao);
    gl.glBindBuffer(b.target, b.id);
    if (offset == 0 && (bytes >= b.size || b.dynamic)) {
        // Orphan the old storage so the driver does not stall on in-flight draws.
        if (bytes > b.size) b.size = bytes;
        gl.glBufferData(b.target, GLsizeiptr(b.size), nullptr, b.dynamic ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW);
    }
    gl.glBufferSubData(b.target, GLintptr(offset), GLsizeiptr(bytes), data);
}

void GLES3Device::DestroyBuffer(BufferHandle buf) {
    auto it = mBuffers.find(buf);
    if (it == mBuffers.end()) return;
    gl.glDeleteBuffers(1, &it->second.id);
    mBuffers.erase(it);
}

// ---- Render targets ---------------------------------------------------------
RenderTargetHandle GLES3Device::CreateRenderTarget(int width, int height, ETextureFormat colour, bool depth) {
    Target t;
    t.width = width;
    t.height = height;
    TextureDesc d;
    d.width = width;
    d.height = height;
    d.format = colour;
    t.texture = CreateTexture(d, nullptr);
    gl.glGenFramebuffers(1, &t.fbo);
    gl.glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
    gl.glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, mTextures[t.texture].id, 0);
    if (depth) {
        gl.glGenRenderbuffers(1, &t.depth);
        gl.glBindRenderbuffer(GL_RENDERBUFFER, t.depth);
        gl.glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height);
        gl.glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, t.depth);
    }
    if (gl.glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        SDL_Log("GLES3Device: render target %dx%d incomplete", width, height);
    RenderTargetHandle h = mNextHandle++;
    mTargets[h] = t;
    SetRenderTarget(mCurrentTarget);
    return h;
}

TextureHandle GLES3Device::RenderTargetTexture(RenderTargetHandle rt) {
    auto it = mTargets.find(rt);
    return it == mTargets.end() ? 0 : it->second.texture;
}

void GLES3Device::DestroyRenderTarget(RenderTargetHandle rt) {
    auto it = mTargets.find(rt);
    if (it == mTargets.end()) return;
    if (mCurrentTarget == rt) SetRenderTarget(0);
    gl.glDeleteFramebuffers(1, &it->second.fbo);
    if (it->second.depth) gl.glDeleteRenderbuffers(1, &it->second.depth);
    DestroyTexture(it->second.texture);
    mTargets.erase(it);
}

void GLES3Device::SetRenderTarget(RenderTargetHandle rt) {
    auto it = mTargets.find(rt);
    if (rt == 0 || it == mTargets.end()) {
        mCurrentTarget = 0;
        gl.glBindFramebuffer(GL_FRAMEBUFFER, 0);
        const ViewportRect& v = mBackBufferViewport;
        gl.glViewport(v.x, v.y, v.width, v.height);
        return;
    }
    mCurrentTarget = rt;
    gl.glBindFramebuffer(GL_FRAMEBUFFER, it->second.fbo);
    gl.glViewport(0, 0, it->second.width, it->second.height);
}

void GLES3Device::Clear(const Colour* colour, const float* depth, const int* stencil) {
    GLbitfield mask = 0;
    if (colour) {
        gl.glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        gl.glClearColor(colour->x, colour->y, colour->z, colour->w);
        mask |= GL_COLOR_BUFFER_BIT;
    }
    if (depth) {
        gl.glDepthMask(GL_TRUE);
        gl.ClearDepth(*depth);
        mask |= GL_DEPTH_BUFFER_BIT;
    }
    if (stencil) {
        gl.glClearStencil(*stencil);
        mask |= GL_STENCIL_BUFFER_BIT;
    }
    // On the back buffer this clears the letterbox bars too (no scissor).
    gl.glDisable(GL_SCISSOR_TEST);
    if (mask) gl.glClear(mask);
}

// ---- Programs ---------------------------------------------------------------
GLuint GLES3Device::Compile(GLenum type, const char* body, ETechnique t) {
    const char* header = mbES ? "#version 300 es\n" : "#version 330 core\n";
    const char* srcs[2] = {header, body};
    GLuint s = gl.glCreateShader(type);
    gl.glShaderSource(s, 2, srcs, nullptr);
    gl.glCompileShader(s);
    GLint ok = 0;
    gl.glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        GLint len = 0;
        gl.glGetShaderiv(s, GL_INFO_LOG_LENGTH, &len);
        std::string log(size_t(len > 1 ? len : 1), '\0');
        gl.glGetShaderInfoLog(s, len, nullptr, log.data());
        SDL_Log("GLES3Device: %s shader for %s failed: %s", type == GL_VERTEX_SHADER ? "vertex" : "fragment",
                TechniqueName(t), log.c_str());
        gl.glDeleteShader(s);
        return 0;
    }
    return s;
}

GLES3Device::Program* GLES3Device::GetProgram(ETechnique t) {
    Program& p = mPrograms[size_t(t)];
    if (p.id || p.failed) return p.id ? &p : nullptr;
    TechniqueSource src = GetTechniqueSource(t);
    GLuint vs = Compile(GL_VERTEX_SHADER, src.vertex, t);
    GLuint fs = Compile(GL_FRAGMENT_SHADER, src.fragment, t);
    if (!vs || !fs) {
        if (vs) gl.glDeleteShader(vs);
        if (fs) gl.glDeleteShader(fs);
        p.failed = true;
        return nullptr;
    }
    p.id = gl.glCreateProgram();
    gl.glAttachShader(p.id, vs);
    gl.glAttachShader(p.id, fs);
    gl.glLinkProgram(p.id);
    gl.glDeleteShader(vs);
    gl.glDeleteShader(fs);
    GLint ok = 0;
    gl.glGetProgramiv(p.id, GL_LINK_STATUS, &ok);
    if (!ok) {
        GLint len = 0;
        gl.glGetProgramiv(p.id, GL_INFO_LOG_LENGTH, &len);
        std::string log(size_t(len > 1 ? len : 1), '\0');
        gl.glGetProgramInfoLog(p.id, len, nullptr, log.data());
        SDL_Log("GLES3Device: linking %s failed: %s", TechniqueName(t), log.c_str());
        gl.glDeleteProgram(p.id);
        p.id = 0;
        p.failed = true;
        return nullptr;
    }
    gl.glUseProgram(p.id);
    auto loc = [&](const char* n) { return gl.glGetUniformLocation(p.id, n); };
    p.wvp = loc("u_wvp"); p.wvpShadow = loc("u_wvpShadow"); p.secondTex = loc("u_secondTex");
    p.lightColour = loc("u_lightColour"); p.lightDir = loc("u_lightDir"); p.ambient = loc("u_ambient");
    p.diffuse = loc("u_diffuse"); p.fogColour = loc("u_fogColour"); p.fogNear = loc("u_fogNear");
    p.fogRange = loc("u_fogRange"); p.zBias = loc("u_zBias"); p.blurPlanes = loc("u_blurPlanes");
    p.userVec3 = loc("u_userVec3"); p.time = loc("u_time");
    p.alphaRef = loc("u_alphaRef");
    const char* samplers[4] = {"u_tex0", "u_tex1", "u_tex2", "u_tex3"};
    for (int i = 0; i < 4; ++i) {
        GLint l = loc(samplers[i]);
        if (l >= 0) gl.glUniform1i(l, i);
    }
    return &p;
}

int GLES3Device::CompileAllPrograms() {
    int failed = 0;
    for (size_t i = 0; i < size_t(ETechnique::Count); ++i)
        if (!GetProgram(ETechnique(i))) ++failed;
    return failed;
}

void GLES3Device::ReadPixels(int x, int y, int w, int h, void* rgba) {
    gl.glReadPixels(x, y, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
}

// ---- Drawing ----------------------------------------------------------------
void GLES3Device::ApplyState(const DrawCall& c) {
    switch (c.blend) {
    case EBlendMode::Opaque: gl.glDisable(GL_BLEND); break;
    case EBlendMode::Alpha: gl.glEnable(GL_BLEND); gl.glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); break;
    case EBlendMode::Additive: gl.glEnable(GL_BLEND); gl.glBlendFunc(GL_SRC_ALPHA, GL_ONE); break;
    case EBlendMode::Add: gl.glEnable(GL_BLEND); gl.glBlendFunc(GL_ONE, GL_ONE); break;
    case EBlendMode::Multiply: gl.glEnable(GL_BLEND); gl.glBlendFunc(GL_DST_COLOR, GL_ZERO); break;
    }
    switch (c.depth) {
    case EDepthMode::Off: gl.glDisable(GL_DEPTH_TEST); gl.glDepthMask(GL_FALSE); break;
    case EDepthMode::Test: gl.glEnable(GL_DEPTH_TEST); gl.glDepthFunc(GL_LEQUAL); gl.glDepthMask(GL_FALSE); break;
    case EDepthMode::TestWrite: gl.glEnable(GL_DEPTH_TEST); gl.glDepthFunc(GL_LEQUAL); gl.glDepthMask(GL_TRUE); break;
    case EDepthMode::Write: gl.glDisable(GL_DEPTH_TEST); gl.glDepthMask(GL_TRUE); break;
    }
    // D3D9 treats clockwise-on-screen triangles as front faces. D3D screen space
    // is y-down while GL window space is y-up, so the same triangles are
    // counter-clockwise in GL: the GL default.
    gl.glFrontFace(GL_CCW);
    switch (c.cull) {
    case ECullMode::None: gl.glDisable(GL_CULL_FACE); break;
    case ECullMode::Back: gl.glEnable(GL_CULL_FACE); gl.glCullFace(GL_BACK); break;
    case ECullMode::Front: gl.glEnable(GL_CULL_FACE); gl.glCullFace(GL_FRONT); break;
    }
}

void GLES3Device::BindVertexFormat(EVertexFormat f) {
    const GLsizei stride = GLsizei(VertexStride(f));
    auto attr = [&](GLuint loc, GLint n, GLenum type, GLboolean norm, size_t offset) {
        gl.glEnableVertexAttribArray(loc);
        gl.glVertexAttribPointer(loc, n, type, norm, stride, reinterpret_cast<const void*>(offset));
    };
    for (GLuint i = 0; i < 5; ++i) gl.glDisableVertexAttribArray(i);
    gl.glVertexAttrib4f(kAttribNormal, 0, 1, 0, 0);
    gl.glVertexAttrib4f(kAttribColour, 1, 1, 1, 1);
    gl.glVertexAttrib4f(kAttribUV0, 0, 0, 0, 1);
    gl.glVertexAttrib4f(kAttribUV1, 0, 0, 0, 1);
    attr(kAttribPosition, 3, GL_FLOAT, GL_FALSE, 0);
    switch (f) {
    case EVertexFormat::Position: break;
    case EVertexFormat::PositionTex: attr(kAttribUV0, 2, GL_FLOAT, GL_FALSE, 12); break;
    case EVertexFormat::PositionTex2:
        attr(kAttribUV0, 2, GL_FLOAT, GL_FALSE, 12);
        attr(kAttribUV1, 2, GL_FLOAT, GL_FALSE, 20);
        break;
    case EVertexFormat::PositionColourTex:
    case EVertexFormat::Particle:
        attr(kAttribColour, 4, GL_UNSIGNED_BYTE, GL_TRUE, 12);
        attr(kAttribUV0, 2, GL_FLOAT, GL_FALSE, 16);
        if (f == EVertexFormat::PositionColourTex) attr(kAttribUV1, 2, GL_FLOAT, GL_FALSE, 16);
        break;
    case EVertexFormat::PositionNormalTex:
        attr(kAttribNormal, 3, GL_FLOAT, GL_FALSE, 12);
        attr(kAttribUV0, 2, GL_FLOAT, GL_FALSE, 24);
        break;
    case EVertexFormat::PositionNormalTex2:
        attr(kAttribNormal, 3, GL_FLOAT, GL_FALSE, 12);
        attr(kAttribUV0, 2, GL_FLOAT, GL_FALSE, 24);
        attr(kAttribUV1, 2, GL_FLOAT, GL_FALSE, 32);
        break;
    default: break;
    }
}

void GLES3Device::Draw(const DrawCall& c) {
    if (!c.constants || c.count == 0) return;
    Program* p = GetProgram(c.technique);
    if (!p) return;
    auto vb = mBuffers.find(c.vertexBuffer);
    if (vb == mBuffers.end()) return;
    gl.glUseProgram(p->id);
    const ShaderConstants& k = *c.constants;
    if (p->wvp >= 0) gl.glUniformMatrix4fv(p->wvp, 1, GL_FALSE, k.worldViewProj.Data());
    if (p->wvpShadow >= 0) gl.glUniformMatrix4fv(p->wvpShadow, 1, GL_FALSE, k.worldViewProjShadow.Data());
    if (p->secondTex >= 0) gl.glUniformMatrix4fv(p->secondTex, 1, GL_FALSE, k.secondTexture.Data());
    if (p->lightColour >= 0) gl.glUniform4fv(p->lightColour, 1, &k.lightColour.x);
    if (p->lightDir >= 0) gl.glUniform3fv(p->lightDir, 1, &k.lightDirection.x);
    if (p->ambient >= 0) gl.glUniform4fv(p->ambient, 1, &k.ambientColour.x);
    if (p->diffuse >= 0) gl.glUniform4fv(p->diffuse, 1, &k.diffuseColour.x);
    if (p->fogColour >= 0) gl.glUniform4fv(p->fogColour, 1, &k.fogColour.x);
    if (p->fogNear >= 0) gl.glUniform1f(p->fogNear, k.fogNear);
    if (p->fogRange >= 0) gl.glUniform1f(p->fogRange, k.fogRange);
    if (p->zBias >= 0) gl.glUniform1f(p->zBias, k.zBias);
    if (p->blurPlanes >= 0) {
        const float bp[4] = {k.nearBlurPlaneStart, k.nearBlurPlaneRange, k.farBlurPlaneStart, k.farBlurPlaneRange};
        gl.glUniform4fv(p->blurPlanes, 1, bp);
    }
    if (p->userVec3 >= 0) gl.glUniform4fv(p->userVec3, 1, &k.userVec3.x);
    if (p->time >= 0) gl.glUniform1f(p->time, k.time);
    if (p->alphaRef >= 0) gl.glUniform1f(p->alphaRef, c.alphaRef);

    for (int i = 0; i < 4; ++i) {
        gl.glActiveTexture(GL_TEXTURE0 + GLenum(i));
        auto t = mTextures.find(c.textures[i]);
        gl.glBindTexture(GL_TEXTURE_2D, t == mTextures.end() ? 0 : t->second.id);
    }
    gl.glActiveTexture(GL_TEXTURE0);
    ApplyState(c);

    gl.glBindVertexArray(mVao);
    gl.glBindBuffer(GL_ARRAY_BUFFER, vb->second.id);
    BindVertexFormat(c.vertexFormat);

    static const GLenum kModes[] = {GL_TRIANGLES, GL_TRIANGLE_STRIP, GL_TRIANGLE_FAN, GL_LINES, GL_LINE_STRIP, GL_POINTS};
    GLenum mode = kModes[size_t(c.primitive)];
    auto ib = mBuffers.find(c.indexBuffer);
    if (c.indexBuffer && ib != mBuffers.end()) {
        gl.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ib->second.id);
        gl.glDrawElements(mode, GLsizei(c.count), GL_UNSIGNED_SHORT,
                          reinterpret_cast<const void*>(size_t(c.first) * sizeof(uint16_t)));
    } else {
        gl.glDrawArrays(mode, GLint(c.first), GLsizei(c.count));
    }
}

} // namespace gles3
} // namespace XBJam
