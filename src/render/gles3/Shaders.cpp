#include "render/gles3/Shaders.h"

namespace XBJam::gles3 {

namespace {

// ---------------------------------------------------------------------------
// Shared declarations
#define COMMON_UNIFORMS                                                            \
    "precision highp float;\n"                                                     \
    "uniform mat4 u_wvp;\n"                                                        \
    "uniform mat4 u_wvpShadow;\n"                                                  \
    "uniform mat4 u_secondTex;\n"                                                  \
    "uniform vec4 u_lightColour;\n"                                                \
    "uniform vec3 u_lightDir;\n"                                                   \
    "uniform vec4 u_ambient;\n"                                                    \
    "uniform vec4 u_diffuse;\n"                                                    \
    "uniform vec4 u_fogColour;\n"                                                  \
    "uniform float u_fogNear;\n"                                                   \
    "uniform float u_fogRange;\n"                                                  \
    "uniform float u_zBias;\n"                                                     \
    "uniform vec4 u_blurPlanes;\n" /* nearStart, nearRange, farStart, farRange */ \
    "uniform vec4 u_userVec3;\n"                                                   \
    "uniform float u_time;\n"

// The z a Direct3D projection would give (0 at the near plane, w at the far one): the
// original's fog and depth of field are measured with it.
#define CLIP_Z "((gl_Position.z + gl_Position.w) * 0.5)"

#define VS_INPUTS                                  \
    "layout(location = 0) in vec4 a_position;\n"   \
    "layout(location = 1) in vec3 a_normal;\n"     \
    "layout(location = 2) in vec4 a_colour;\n"     \
    "layout(location = 3) in vec2 a_uv0;\n"        \
    "layout(location = 4) in vec2 a_uv1;\n"

#define FS_HEADER                                  \
    COMMON_UNIFORMS                                \
    "uniform float u_alphaRef;\n"                  \
    "uniform sampler2D u_tex0;\n"                  \
    "uniform sampler2D u_tex1;\n"                  \
    "uniform sampler2D u_tex2;\n"                  \
    "uniform sampler2D u_tex3;\n"                  \
    "out vec4 o_colour;\n"

// The device's alpha test: only pixels with more alpha than DrawCall::alphaRef are kept.
#define ALPHA_TEST "  if (o_colour.a <= u_alphaRef) discard;\n"

// Depth-of-field factor: 0.5 in focus, towards 0 nearer than the near plane,
// towards 1 beyond the far plane, kept inside (0.01, 0.99).
#define DEPTH_BLUR_FN                                                                  \
    "float depthBlur(float d) {\n"                                                     \
    "  float b = 0.5;\n"                                                               \
    "  if (d >= u_blurPlanes.z) b = 0.5 + (d - u_blurPlanes.z) / u_blurPlanes.w * 0.5;\n" \
    "  else if (d <= u_blurPlanes.x) b = 0.5 - (u_blurPlanes.x - d) / u_blurPlanes.y * 0.5;\n" \
    "  return clamp(b, 0.01, 0.99);\n"                                                 \
    "}\n"

// Shadow moments are stored as two 16-bit fixed-point numbers in RGBA8.
#define MOMENTS_FN                                                                     \
    "vec2 enc16(float v) { v = clamp(v, 0.0, 1.0) * 65535.0; float h = floor(v / 256.0);" \
    " return vec2(h, v - h * 256.0) / 255.0; }\n"                                      \
    "float dec16(vec2 e) { return (e.x * 255.0 * 256.0 + e.y * 255.0) / 65535.0; }\n"  \
    "vec4 encMoments(vec2 m) { return vec4(enc16(m.x), enc16(m.y)); }\n"               \
    "vec2 decMoments(vec4 e) { return vec2(dec16(e.xy), dec16(e.zw)); }\n"

// ---------------------------------------------------------------------------
// Vertex shaders

const char* kVsColoured = COMMON_UNIFORMS VS_INPUTS
    "out vec4 v_colour; out vec2 v_uv0; out vec2 v_uv1;\n"
    "void main() {\n"
    "  gl_Position = u_wvp * a_position;\n"
    "  v_colour = u_diffuse * a_colour;\n"
    "  v_uv0 = a_uv0; v_uv1 = a_uv1;\n"
    "}\n";

const char* kVsZBias = COMMON_UNIFORMS VS_INPUTS
    "out vec4 v_colour; out vec2 v_uv0; out vec2 v_uv1;\n"
    "void main() {\n"
    "  gl_Position = u_wvp * a_position;\n"
    "  gl_Position.z -= 0.002;\n" // 0.001 in Direct3D's half as deep clip space
    "  v_colour = u_diffuse * a_colour;\n"
    "  v_uv0 = a_uv0; v_uv1 = a_uv1;\n"
    "}\n";

// Z_BIAS moves the drawing nearer (negative) or further, less the further away it is.
const char* kVsFog = COMMON_UNIFORMS VS_INPUTS
    "out vec4 v_colour; out vec2 v_uv0; out float v_fog;\n"
    "void main() {\n"
    "  gl_Position = u_wvp * a_position;\n"
    "  float z = " CLIP_Z ";\n"
    "  if (u_zBias != 0.0) { z += u_zBias / z; gl_Position.z = z * 2.0 - gl_Position.w; }\n"
    "  v_colour = u_diffuse * u_lightColour * a_colour;\n"
    "  v_uv0 = a_uv0;\n"
    "  v_fog = clamp((z - u_fogNear) / u_fogRange, 0.0, 1.0);\n"
    "}\n";

const char* kVsLit = COMMON_UNIFORMS VS_INPUTS
    "out vec4 v_colour; out vec2 v_uv0;\n"
    "void main() {\n"
    "  gl_Position = u_wvp * a_position;\n"
    "  float ndl = clamp(dot(a_normal, -u_lightDir), 0.0, 1.0);\n"
    "  v_colour = vec4(vec3(ndl) + u_ambient.rgb, 1.0) * u_diffuse * u_lightColour;\n"
    "  v_uv0 = a_uv0;\n"
    "}\n";

const char* kVsShadowLit = COMMON_UNIFORMS VS_INPUTS
    "out vec4 v_colour; out vec2 v_uv0; out vec2 v_uv1; out vec4 v_shadowPos; out float v_fog;\n"
    "void main() {\n"
    "  gl_Position = u_wvp * a_position;\n"
    "  v_uv0 = a_uv0;\n"
    "  v_uv1 = (u_secondTex * vec4(a_uv1, 0.0, 1.0)).xy;\n"
    "  v_shadowPos = u_wvpShadow * a_position;\n"
    "  float ndl = clamp(dot(a_normal, -u_lightDir), 0.0, 1.0);\n"
    "  v_colour = vec4(vec3(ndl), 1.0) * u_diffuse * u_lightColour;\n"
    "  v_fog = clamp((" CLIP_Z " - u_fogNear) / u_fogRange, 0.0, 1.0);\n"
    "}\n";

const char* kVsShadowMap = COMMON_UNIFORMS VS_INPUTS
    "out vec2 v_uv0; out float v_depth;\n"
    "void main() {\n"
    "  gl_Position = u_wvp * a_position;\n"
    "  v_uv0 = a_uv0;\n"
    "  v_depth = gl_Position.z / gl_Position.w * 0.5 + 0.5;\n"
    "}\n";

const char* kVsGlowBlur = COMMON_UNIFORMS VS_INPUTS
    "out vec2 v_uv0; out float v_viewDepth;\n"
    "void main() {\n"
    "  gl_Position = u_wvp * a_position;\n"
    "  v_uv0 = a_uv0;\n"
    "  v_viewDepth = " CLIP_Z ";\n"
    "}\n";

const char* kVsPost = COMMON_UNIFORMS VS_INPUTS
    "out vec2 v_uv0;\n"
    "void main() { gl_Position = u_wvp * a_position; v_uv0 = a_uv0; }\n";

// TestShaders "WobbleVertex2D/3D": vertices sway on sine waves driven by time.
const char* kVsWobble2D = COMMON_UNIFORMS VS_INPUTS
    "out vec4 v_colour; out vec2 v_uv0;\n"
    "void main() {\n"
    "  vec4 p = a_position;\n"
    "  const float s = 5.0;\n"
    "  p.x += (sin((u_time + a_position.y * 3.1) * 10.0) - 0.5) * s;\n"
    "  p.y += (sin((u_time + a_position.x * 3.2) * 10.0) - 0.5) * s;\n"
    "  gl_Position = u_wvp * p;\n"
    "  v_colour = u_diffuse * a_colour; v_uv0 = a_uv0;\n"
    "}\n";

const char* kVsWobble3D = COMMON_UNIFORMS VS_INPUTS
    "out vec4 v_colour; out vec2 v_uv0;\n"
    "void main() {\n"
    "  vec4 p = a_position;\n"
    "  p.x += (sin((u_time + a_position.z * 3.1) * 10.0) - 0.5) * u_userVec3.x;\n"
    "  p.y += (sin((u_time + a_position.x * 3.2) * 10.0) - 0.5) * u_userVec3.y;\n"
    "  p.z += (sin((u_time + a_position.y * 3.3) * 10.0) - 0.5) * u_userVec3.z;\n"
    "  gl_Position = u_wvp * p;\n"
    "  v_colour = u_diffuse * a_colour; v_uv0 = a_uv0;\n"
    "}\n";

// ---------------------------------------------------------------------------
// Fragment shaders

const char* kFsColour = FS_HEADER
    "in vec4 v_colour; in vec2 v_uv0; in vec2 v_uv1;\n"
    "void main() { o_colour = v_colour; }\n";

const char* kFsTextured = FS_HEADER
    "in vec4 v_colour; in vec2 v_uv0; in vec2 v_uv1;\n"
    "void main() {\n"
    "  o_colour = texture(u_tex0, v_uv0) * v_colour;\n" ALPHA_TEST
    "}\n";

const char* kFsTexturedFog = FS_HEADER
    "in vec4 v_colour; in vec2 v_uv0; in float v_fog;\n"
    "void main() {\n"
    "  vec4 c = texture(u_tex0, v_uv0) * v_colour;\n"
    "  o_colour = c.a == 0.0 ? c : vec4(mix(c.rgb, u_fogColour.rgb, v_fog), c.a);\n" ALPHA_TEST
    "}\n";

const char* kFsTexturedLit = FS_HEADER
    "in vec4 v_colour; in vec2 v_uv0;\n"
    "void main() {\n"
    "  o_colour = texture(u_tex0, v_uv0) * v_colour;\n" ALPHA_TEST
    "}\n";

// BT.601 video-range YUV to RGB, used by the (unused in the port) camera feeds.
#define YUV_FN                                                                         \
    "vec4 yuvToRgb(float y, float u, float v) {\n"                                     \
    "  float c = 1.164 * (y - 0.0625);\n"                                              \
    "  return vec4(c + 1.596 * (v - 0.5), c - 0.391 * (u - 0.5) - 0.813 * (v - 0.5),\n" \
    "              c + 2.018 * (u - 0.5), 1.0);\n"                                     \
    "}\n"

const char* kFsCameraCopy = FS_HEADER YUV_FN
    "in vec4 v_colour; in vec2 v_uv0; in vec2 v_uv1;\n"
    "void main() { vec4 t = texture(u_tex0, v_uv0); o_colour = yuvToRgb(t.g, t.b, t.r); }\n";

const char* kFsCameraRemoteCopy = FS_HEADER YUV_FN
    "in vec4 v_colour; in vec2 v_uv0; in vec2 v_uv1;\n"
    "void main() {\n"
    "  o_colour = yuvToRgb(texture(u_tex2, v_uv0).r, texture(u_tex3, v_uv0).r, texture(u_tex0, v_uv0).r);\n"
    "}\n";

const char* kFsVideo = FS_HEADER YUV_FN
    "in vec4 v_colour; in vec2 v_uv0; in vec2 v_uv1;\n"
    "void main() {\n"
    "  o_colour = yuvToRgb(texture(u_tex0, v_uv0).r, texture(u_tex2, v_uv0).r, texture(u_tex3, v_uv0).r);\n"
    "}\n";

// Variance shadow map lookup: the original's trilinear sampling, by hand because the moments are
// packed. Outside the map its sampler reads the white border, which is "not in shadow". The smaller
// copies lie side by side in u_tex2 (CPostProcess::BlurShadowMap): the first at the left, the others
// in a column beside it.
#define VSM_FN                                                                          \
    MOMENTS_FN                                                                          \
    "vec2 momentsAt(ivec2 p, int level, int full) {\n"                                  \
    "  int size = full >> level;\n"                                                     \
    "  if (p.x < 0 || p.y < 0 || p.x >= size || p.y >= size) return vec2(1.0);\n"       \
    "  if (level == 0) return decMoments(texelFetch(u_tex1, p, 0));\n"                  \
    "  ivec2 at = level == 1 ? ivec2(0) : ivec2(full / 2, full / 2 - (full >> (level - 1)));\n" \
    "  return decMoments(texelFetch(u_tex2, at + p, 0));\n"                             \
    "}\n"                                                                               \
    "vec2 momentsIn(vec2 uv, int level, int full) {\n"                                  \
    "  vec2 t = uv * float(full >> level) - 0.5;\n"                                     \
    "  ivec2 i = ivec2(floor(t)); vec2 f = fract(t);\n"                                 \
    "  return mix(mix(momentsAt(i, level, full), momentsAt(i + ivec2(1, 0), level, full), f.x),\n" \
    "             mix(momentsAt(i + ivec2(0, 1), level, full), momentsAt(i + ivec2(1, 1), level, full), f.x), f.y);\n" \
    "}\n"                                                                               \
    "float shadowAttenuation(vec3 sc) {\n"                                              \
    "  int full = textureSize(u_tex1, 0).x;\n"                                          \
    "  vec2 dx = dFdx(sc.xy) * float(full), dy = dFdy(sc.xy) * float(full);\n"          \
    "  float smallest = textureSize(u_tex2, 0).y == full / 2 ? log2(float(full) / 32.0) : 0.0;\n" \
    "  float lod = clamp(0.5 * log2(max(max(dot(dx, dx), dot(dy, dy)), 1.0)), 0.0, smallest);\n" \
    "  int level = int(lod); float further = fract(lod);\n"                             \
    "  vec2 m = momentsIn(sc.xy, level, full);\n"                                       \
    "  if (further > 0.0) m = mix(m, momentsIn(sc.xy, level + 1, full), further);\n"    \
    "  if (sc.z <= m.x || m.x > 0.999) return 1.0;\n"                                  \
    "  float variance = clamp(m.y - m.x * m.x + 0.001, 0.0, 1.0);\n"                    \
    "  float d = sc.z - m.x;\n"                                                         \
    "  return pow(variance / (variance + d * d), 4.0);\n"                               \
    "}\n"                                                                               \
    "vec3 shadowCoord(vec4 p) { vec3 s = p.xyz / p.w; return s * 0.5 + 0.5; }\n"

const char* kFsShadowLit = FS_HEADER VSM_FN
    "in vec4 v_colour; in vec2 v_uv0; in vec2 v_uv1; in vec4 v_shadowPos; in float v_fog;\n"
    "void main() {\n"
    "  float att = u_zBias != 0.0 ? shadowAttenuation(shadowCoord(v_shadowPos)) : 1.0;\n"
    "  vec4 lit = v_colour * att + u_ambient; lit.a = v_colour.a;\n"
    "  vec4 c = texture(u_tex0, v_uv0) * lit;\n"
    "  o_colour = mix(c, u_fogColour, v_fog);\n" ALPHA_TEST
    "}\n";

const char* kFsShadowLit2Tex = FS_HEADER VSM_FN
    "in vec4 v_colour; in vec2 v_uv0; in vec2 v_uv1; in vec4 v_shadowPos; in float v_fog;\n"
    "void main() {\n"
    "  float att = shadowAttenuation(shadowCoord(v_shadowPos));\n"
    "  vec4 lit = v_colour * att + u_ambient; lit.a = v_colour.a;\n"
    "  vec4 base = texture(u_tex0, v_uv0);\n"
    "  vec4 second = texture(u_tex3, v_uv1);\n"
    "  if (any(lessThan(v_uv1, vec2(0.0))) || any(greaterThan(v_uv1, vec2(1.0)))) second = vec4(0.0);\n"
    "  base.rgb = mix(base.rgb, second.rgb, second.a);\n"
    "  o_colour = mix(base * lit, u_fogColour, v_fog);\n" ALPHA_TEST
    "}\n";

// The depth is written with the bias the original sets on the device (0x821fb800): 0.001, and
// twice the slope.
#define BIASED_MOMENTS                                                                  \
    "  float z = v_depth + 0.001 + 2.0 * max(abs(dFdx(v_depth)), abs(dFdy(v_depth)));\n" \
    "  o_colour = encMoments(vec2(z, z * z));\n"

const char* kFsShadowMap = FS_HEADER MOMENTS_FN
    "in vec2 v_uv0; in float v_depth;\n"
    "void main() {\n"
    BIASED_MOMENTS
    "  if (u_zBias != 0.0 && texture(u_tex0, v_uv0).a == 0.0) discard;\n"
    "}\n";

const char* kFsShadowMapAlphaTest = FS_HEADER MOMENTS_FN
    "in vec2 v_uv0; in float v_depth;\n"
    "void main() {\n"
    BIASED_MOMENTS
    "  if (texture(u_tex0, v_uv0).a == 0.0) discard;\n"
    "}\n";

// Separable 5-tap Gaussian [1 4 6 4 1] / 16 over the packed moments.
#define VARIANCE_BLUR(DIR, OTHER_WAYS)                                                  \
    FS_HEADER MOMENTS_FN                                                                \
    "in vec2 v_uv0;\n"                                                                  \
    "void main() {\n"                                                                   \
    "  ivec2 size = textureSize(u_tex0, 0);\n"                                          \
    "  ivec2 p = ivec2(v_uv0 * vec2(size));\n" OTHER_WAYS                               \
    "  const float w[5] = float[5](1.0, 4.0, 6.0, 4.0, 1.0);\n"                         \
    "  vec2 m = vec2(0.0);\n"                                                           \
    "  for (int i = 0; i < 5; ++i) {\n"                                                 \
    "    ivec2 q = clamp(p + " DIR " * (i - 2), ivec2(0), size - 1);\n"                 \
    "    m += decMoments(texelFetch(u_tex0, q, 0)) * (w[i] / 16.0);\n"                  \
    "  }\n"                                                                             \
    "  o_colour = encMoments(m);\n"                                                     \
    "}\n"

// The original makes each smaller copy of the map with the vertical pass too. Its four filtered
// reads then fall between two columns and on four rows. u_userVec3.z: 1 for that, 2 to only copy.
#define SMALLER_COPY                                                                    \
    "  if (u_userVec3.z > 1.5) { o_colour = texelFetch(u_tex0, p, 0); return; }\n"      \
    "  if (u_userVec3.z > 0.5) {\n"                                                     \
    "    ivec2 c = ivec2(v_uv0 * vec2(size / 2)) * 2;\n"                                \
    "    const float r[4] = float[4](2.0, 6.0, 6.0, 2.0);\n"                            \
    "    vec2 s = vec2(0.0);\n"                                                         \
    "    for (int y = 0; y < 4; ++y)\n"                                                 \
    "      for (int x = 0; x < 2; ++x)\n"                                               \
    "        s += decMoments(texelFetch(u_tex0, clamp(c + ivec2(x, y - 1), ivec2(0), size - 1), 0)) * (r[y] / 32.0);\n" \
    "    o_colour = encMoments(s);\n"                                                   \
    "    return;\n"                                                                     \
    "  }\n"

const char* kFsHorizontalVariance = VARIANCE_BLUR("ivec2(1, 0)", "");
const char* kFsVerticalVariance = VARIANCE_BLUR("ivec2(0, 1)", SMALLER_COPY);

const char* kFsParticle = FS_HEADER
    "in vec4 v_colour; in vec2 v_uv0; in vec2 v_uv1;\n"
    "void main() { o_colour = v_colour * texture(u_tex0, v_uv0); }\n";

const char* kFsGlowBlur = FS_HEADER DEPTH_BLUR_FN
    "in vec2 v_uv0; in float v_viewDepth;\n"
    "void main() {\n"
    "  if (u_zBias == 1.0 && texture(u_tex0, v_uv0).a < 1.0) discard;\n"
    "  o_colour = vec4(u_diffuse.rgb, depthBlur(v_viewDepth));\n"
    "}\n";

const char* kFsGlowBlurAlphaTest = FS_HEADER DEPTH_BLUR_FN
    "in vec2 v_uv0; in float v_viewDepth;\n"
    "void main() {\n"
    "  if (texture(u_tex0, v_uv0).a < 1.0) discard;\n"
    "  o_colour = vec4(u_diffuse.rgb, depthBlur(v_viewDepth));\n"
    "}\n";

const char* kFsPostCopy = FS_HEADER
    "in vec2 v_uv0;\n"
    "void main() { o_colour = texture(u_tex0, v_uv0); }\n";

// Scene colour with the depth-of-field factor from the blur pass in alpha.
const char* kFsPostCalcBlur = FS_HEADER
    "in vec2 v_uv0;\n"
    "void main() { o_colour = vec4(texture(u_tex0, v_uv0).rgb, texture(u_tex1, v_uv0).a); }\n";

// Small box blur used when making the quarter-resolution image.
const char* kFsPostScaled = FS_HEADER
    "in vec2 v_uv0;\n"
    "void main() {\n"
    "  vec2 o = vec2(0.003, 0.005);\n"
    "  o_colour = (texture(u_tex0, v_uv0 + vec2(-o.x, -o.y)) + texture(u_tex0, v_uv0 + vec2(-o.x, o.y)) +\n"
    "              texture(u_tex0, v_uv0 + vec2(o.x, o.y)) + texture(u_tex0, v_uv0 + vec2(o.x, -o.y)) +\n"
    "              texture(u_tex0, v_uv0)) * 0.2;\n"
    "}\n";

// Depth of field: 8 taps on a disc whose radius grows with the blur factor,
// each tap mixing the full- and quarter-resolution images by its own blur, and
// down-weighting sharp taps in front of the centre to limit halo leaking.
const char* kFsPost = FS_HEADER
    "in vec2 v_uv0;\n"
    "const vec2 kDisc[8] = vec2[8](vec2(0.0, 0.0), vec2(0.527837, -0.085868), vec2(-0.040088, 0.536087),\n"
    "  vec2(-0.670445, -0.179949), vec2(-0.419418, -0.616039), vec2(0.440453, -0.639399),\n"
    "  vec2(-0.757088, 0.349334), vec2(0.574619, 0.685879));\n"
    "void main() {\n"
    "  vec4 centre = texture(u_tex0, v_uv0);\n"
    "  float radius = abs(centre.a * 10.0 - 5.0);\n"
    "  vec2 hiPixel = 1.0 / vec2(textureSize(u_tex0, 0));\n"
    "  vec2 loPixel = 1.0 / vec2(textureSize(u_tex1, 0));\n"
    "  vec4 sum = vec4(0.0);\n"
    "  for (int i = 0; i < 8; ++i) {\n"
    "    vec4 lo = texture(u_tex1, v_uv0 + loPixel * kDisc[i] * radius * 0.4);\n"
    "    vec4 hi = texture(u_tex0, v_uv0 + hiPixel * kDisc[i] * radius);\n"
    "    vec4 tap = mix(hi, lo, abs(hi.a * 2.0 - 1.0));\n"
    "    float w = tap.a >= centre.a ? 1.0 : abs(tap.a * 2.0 - 1.0);\n"
    "    sum += vec4(tap.rgb * w, w);\n"
    "  }\n"
    "  o_colour = vec4(sum.rgb / max(sum.a, 1e-4), 1.0);\n"
    "}\n";

const char* kFsStencil = FS_HEADER
    "in vec4 v_colour; in vec2 v_uv0; in vec2 v_uv1;\n"
    "void main() {\n"
    "  vec4 c = texture(u_tex0, v_uv0) * v_colour;\n"
    "  c.a *= texture(u_tex1, v_uv1).a;\n"
    "  o_colour = c;\n"
    "}\n";

const char* kFsCameraStencil = FS_HEADER YUV_FN
    "in vec4 v_colour; in vec2 v_uv0; in vec2 v_uv1;\n"
    "void main() {\n"
    "  vec4 t = texture(u_tex0, v_uv0);\n"
    "  vec4 c = yuvToRgb(t.g, t.b, t.r); c.a = texture(u_tex1, v_uv1).a;\n"
    "  o_colour = c * v_colour;\n"
    "}\n";

const char* kFsCameraRemoteStencil = FS_HEADER YUV_FN
    "in vec4 v_colour; in vec2 v_uv0; in vec2 v_uv1;\n"
    "void main() {\n"
    "  vec2 half_uv = v_uv0 * 0.5;\n"
    "  vec4 c = yuvToRgb(texture(u_tex0, v_uv0).r, texture(u_tex2, half_uv).r, texture(u_tex3, half_uv).r);\n"
    "  c.a = texture(u_tex1, v_uv1).a;\n"
    "  o_colour = c * v_colour;\n"
    "}\n";

const char* kFsWobblePixel = FS_HEADER
    "in vec4 v_colour; in vec2 v_uv0; in vec2 v_uv1;\n"
    "void main() {\n"
    "  vec2 uv = v_uv0;\n"
    "  uv.x += (sin((u_time + v_uv0.y * 3.0) * 10.0) - 0.5) * 0.005;\n"
    "  uv.y += (sin((u_time + v_uv0.x * 3.0) * 10.0) - 0.5) * 0.005;\n"
    "  o_colour = texture(u_tex0, uv) * v_colour;\n"
    "}\n";

// Pie-chart wedge: the texel is kept when it lies between two lines through the
// centre (u_userVec3.xy); u_ambient holds the two line directions and
// u_userVec3.z selects the inside (0) or outside (1) of the wedge.
const char* kFsPieSlice = FS_HEADER
    "in vec4 v_colour; in vec2 v_uv0; in vec2 v_uv1;\n"
    "void main() {\n"
    "  vec2 d = v_uv0 - u_userVec3.xy;\n"
    "  float side1 = u_ambient.r * d.y - u_ambient.g * d.x;\n"
    "  float side2 = u_ambient.b * d.y - u_ambient.a * d.x;\n"
    "  bool blank = u_userVec3.z != 0.0 ? (side1 >= 0.0 || side2 <= 0.0) : (side1 >= 0.0 && side2 <= 0.0);\n"
    "  o_colour = blank ? vec4(0.0) : texture(u_tex0, v_uv0) * v_colour;\n"
    "}\n";

} // namespace

TechniqueSource GetTechniqueSource(ETechnique t) {
    switch (t) {
    case ETechnique::DefaultNonTextured: return {kVsColoured, kFsColour};
    case ETechnique::DefaultTextured: return {kVsColoured, kFsTextured};
    case ETechnique::DefaultTexturedFog: return {kVsFog, kFsTexturedFog};
    case ETechnique::DefaultTexturedLit: return {kVsLit, kFsTexturedLit};
    case ETechnique::DefaultCameraTextureCopy: return {kVsColoured, kFsCameraCopy};
    case ETechnique::DefaultCameraRemoteTextureCopy: return {kVsColoured, kFsCameraRemoteCopy};
    case ETechnique::DefaultShadowNonTextured: return {kVsColoured, kFsColour};
    case ETechnique::DefaultShadowTextured: return {kVsColoured, kFsTextured};
    case ETechnique::DefaultShadowTexturedLit: return {kVsShadowLit, kFsShadowLit};
    case ETechnique::DefaultShadowTexturedLit2Tex: return {kVsShadowLit, kFsShadowLit2Tex};
    case ETechnique::DefaultShadowMap: return {kVsShadowMap, kFsShadowMap};
    case ETechnique::DefaultShadowMapAlphaTest: return {kVsShadowMap, kFsShadowMapAlphaTest};
    case ETechnique::DefaultVideo: return {kVsColoured, kFsVideo};
    case ETechnique::DefaultParticle: return {kVsColoured, kFsParticle};
    case ETechnique::DefaultParticle2D: return {kVsColoured, kFsParticle};
    case ETechnique::DefaultGlowAndBlur: return {kVsGlowBlur, kFsGlowBlur};
    case ETechnique::DefaultGlowAndBlurAlphaTest: return {kVsGlowBlur, kFsGlowBlurAlphaTest};
    case ETechnique::DefaultPostApplyGlow: return {kVsPost, kFsPostCopy};
    case ETechnique::DefaultPostCalcBlurEffect: return {kVsPost, kFsPostCalcBlur};
    case ETechnique::DefaultPostScaledEffect: return {kVsPost, kFsPostScaled};
    case ETechnique::DefaultPostEffect: return {kVsPost, kFsPost};
    case ETechnique::DefaultPostCopy: return {kVsPost, kFsPostCopy};
    case ETechnique::HorizontalDepthVariance: return {kVsPost, kFsHorizontalVariance};
    case ETechnique::VerticalDepthVariance: return {kVsPost, kFsVerticalVariance};
    case ETechnique::WobbleVertex2D: return {kVsWobble2D, kFsTextured};
    case ETechnique::WobbleVertex3D: return {kVsWobble3D, kFsTextured};
    case ETechnique::WobblePixel: return {kVsColoured, kFsWobblePixel};
    case ETechnique::DefaultTexturedZBias: return {kVsZBias, kFsTextured};
    case ETechnique::StencilTextured: return {kVsColoured, kFsStencil};
    case ETechnique::CameraStencilTextured: return {kVsColoured, kFsCameraStencil};
    case ETechnique::CameraRemoteStencilTextured: return {kVsColoured, kFsCameraRemoteStencil};
    case ETechnique::PieSlice: return {kVsColoured, kFsPieSlice};
    default: return {kVsColoured, kFsTextured};
    }
}

} // namespace XBJam::gles3
