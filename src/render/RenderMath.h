#pragma once
// Small vector/matrix library for the renderer.
//
// Convention: column vectors, v' = M * v, matrices stored column-major (as
// OpenGL expects). XBJam used D3DX left-handed matrices (row vectors); the
// original HLSL multiplies mul(g_matWVP, pos), i.e. the engine uploaded the
// transposed matrix, which is the same maths as here. Left-handed view space
// (+Z into the screen) is kept so camera data from the game scripts is used
// unchanged. Projection matrices produce OpenGL clip space (z in [-w, w]).
#include <cmath>
#include <cstdint>

#include "engine/RenderObject.h" // CVector2 / CVector3 (engine core vector types)

namespace XBJam {

constexpr float kPi = 3.14159265358979323846f;

struct Vec2 {
    float x = 0, y = 0;
    constexpr Vec2() = default;
    constexpr Vec2(float x_, float y_) : x(x_), y(y_) {}
    constexpr Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
    constexpr Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
    constexpr Vec2 operator*(float s) const { return {x * s, y * s}; }
    constexpr bool operator==(const Vec2&) const = default;
    // The engine core's vector type (CRenderObject::SetPosition takes one).
    constexpr operator CVector2() const { return {x, y}; }
};

struct Vec3 {
    float x = 0, y = 0, z = 0;
    constexpr Vec3() = default;
    constexpr Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    constexpr Vec3 operator+(Vec3 o) const { return {x + o.x, y + o.y, z + o.z}; }
    constexpr Vec3 operator-(Vec3 o) const { return {x - o.x, y - o.y, z - o.z}; }
    constexpr Vec3 operator-() const { return {-x, -y, -z}; }
    constexpr Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    constexpr bool operator==(const Vec3&) const = default;
};

struct Vec4 {
    float x = 0, y = 0, z = 0, w = 0;
    constexpr Vec4() = default;
    constexpr Vec4(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}
    constexpr Vec4(Vec3 v, float w_) : x(v.x), y(v.y), z(v.z), w(w_) {}
    constexpr Vec4 operator*(float s) const { return {x * s, y * s, z * s, w * s}; }
    constexpr Vec4 operator*(Vec4 o) const { return {x * o.x, y * o.y, z * o.z, w * o.w}; }
    constexpr Vec4 operator+(Vec4 o) const { return {x + o.x, y + o.y, z + o.z, w + o.w}; }
    constexpr bool operator==(const Vec4&) const = default;
};

// RGBA colour, components 0..1 (XBJam passed float4 colours to the shaders).
using Colour = Vec4;

constexpr float Dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
constexpr Vec3 Cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float Length(Vec3 v) { return std::sqrt(Dot(v, v)); }
inline Vec3 Normalize(Vec3 v) {
    float l = Length(v);
    return l > 0 ? v * (1.0f / l) : v;
}
constexpr float Lerp(float a, float b, float t) { return a + (b - a) * t; }
constexpr Vec3 Lerp(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }
constexpr float DegToRad(float d) { return d * (kPi / 180.0f); }

struct Mat4 {
    // m[column][row]
    float m[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};

    static constexpr Mat4 Identity() { return {}; }
    const float* Data() const { return &m[0][0]; }

    constexpr float& At(int row, int col) { return m[col][row]; }
    constexpr float At(int row, int col) const { return m[col][row]; }

    constexpr Mat4 operator*(const Mat4& o) const {
        Mat4 r;
        for (int c = 0; c < 4; ++c)
            for (int rr = 0; rr < 4; ++rr) {
                float s = 0;
                for (int k = 0; k < 4; ++k) s += At(rr, k) * o.At(k, c);
                r.At(rr, c) = s;
            }
        return r;
    }
    constexpr Vec4 operator*(Vec4 v) const {
        return {At(0, 0) * v.x + At(0, 1) * v.y + At(0, 2) * v.z + At(0, 3) * v.w,
                At(1, 0) * v.x + At(1, 1) * v.y + At(1, 2) * v.z + At(1, 3) * v.w,
                At(2, 0) * v.x + At(2, 1) * v.y + At(2, 2) * v.z + At(2, 3) * v.w,
                At(3, 0) * v.x + At(3, 1) * v.y + At(3, 2) * v.z + At(3, 3) * v.w};
    }
    constexpr Vec3 TransformPoint(Vec3 p) const {
        Vec4 r = (*this) * Vec4(p, 1.0f);
        return {r.x, r.y, r.z};
    }
    constexpr Vec3 TransformVector(Vec3 v) const {
        Vec4 r = (*this) * Vec4(v, 0.0f);
        return {r.x, r.y, r.z};
    }

    static constexpr Mat4 Translation(Vec3 t) {
        Mat4 r;
        r.At(0, 3) = t.x;
        r.At(1, 3) = t.y;
        r.At(2, 3) = t.z;
        return r;
    }
    static constexpr Mat4 Scale(Vec3 s) {
        Mat4 r;
        r.At(0, 0) = s.x;
        r.At(1, 1) = s.y;
        r.At(2, 2) = s.z;
        return r;
    }
    // Rotations follow D3DX (left-handed: positive angle is clockwise looking down the axis).
    // 0x82209c58
    static Mat4 RotationX(float a) {
        Mat4 r;
        float c = std::cos(a), s = std::sin(a);
        r.At(1, 1) = c; r.At(1, 2) = -s;
        r.At(2, 1) = s; r.At(2, 2) = c;
        return r;
    }
    // 0x82209cf0
    static Mat4 RotationY(float a) {
        Mat4 r;
        float c = std::cos(a), s = std::sin(a);
        r.At(0, 0) = c; r.At(0, 2) = s;
        r.At(2, 0) = -s; r.At(2, 2) = c;
        return r;
    }
    // 0x82209d88
    static Mat4 RotationZ(float a) {
        Mat4 r;
        float c = std::cos(a), s = std::sin(a);
        r.At(0, 0) = c; r.At(0, 1) = -s;
        r.At(1, 0) = s; r.At(1, 1) = c;
        return r;
    }
    // D3DXMatrixRotationYawPitchRoll order: roll (Z), then pitch (X), then yaw (Y).
    static Mat4 RotationYawPitchRoll(float yaw, float pitch, float roll) {
        return RotationY(yaw) * RotationX(pitch) * RotationZ(roll);
    }

    // Left-handed look-at (D3DXMatrixLookAtLH).
    static Mat4 LookAtLH(Vec3 eye, Vec3 at, Vec3 up) {
        Vec3 z = Normalize(at - eye);
        Vec3 x = Normalize(Cross(up, z));
        Vec3 y = Cross(z, x);
        Mat4 r;
        r.At(0, 0) = x.x; r.At(0, 1) = x.y; r.At(0, 2) = x.z; r.At(0, 3) = -Dot(x, eye);
        r.At(1, 0) = y.x; r.At(1, 1) = y.y; r.At(1, 2) = y.z; r.At(1, 3) = -Dot(y, eye);
        r.At(2, 0) = z.x; r.At(2, 1) = z.y; r.At(2, 2) = z.z; r.At(2, 3) = -Dot(z, eye);
        return r;
    }
    // Left-handed perspective (as D3DXMatrixPerspectiveFovLH) mapped to GL clip z.
    static Mat4 PerspectiveFovLH(float fovY, float aspect, float zn, float zf) {
        float ys = 1.0f / std::tan(fovY * 0.5f);
        Mat4 r;
        r.At(0, 0) = ys / aspect;
        r.At(1, 1) = ys;
        r.At(2, 2) = (zf + zn) / (zf - zn);
        r.At(2, 3) = -2.0f * zn * zf / (zf - zn);
        r.At(3, 2) = 1.0f;
        r.At(3, 3) = 0.0f;
        return r;
    }
    // Left-handed off-centre orthographic (D3DXMatrixOrthoOffCenterLH) mapped to GL clip z.
    static constexpr Mat4 OrthoOffCenterLH(float l, float r_, float b, float t, float zn, float zf) {
        Mat4 r;
        r.At(0, 0) = 2.0f / (r_ - l);
        r.At(1, 1) = 2.0f / (t - b);
        r.At(2, 2) = 2.0f / (zf - zn);
        r.At(0, 3) = -(r_ + l) / (r_ - l);
        r.At(1, 3) = -(t + b) / (t - b);
        r.At(2, 3) = -(zf + zn) / (zf - zn);
        return r;
    }
};

// Packed 8-bit RGBA, used in vertex colours.
inline uint32_t PackColour(Colour c) {
    auto q = [](float f) -> uint32_t {
        f = f < 0 ? 0 : (f > 1 ? 1 : f);
        return uint32_t(f * 255.0f + 0.5f);
    };
    return q(c.x) | (q(c.y) << 8) | (q(c.z) << 16) | (q(c.w) << 24);
}

} // namespace XBJam
