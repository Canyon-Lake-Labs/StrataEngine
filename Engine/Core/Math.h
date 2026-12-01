// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Core math types. Header-only, column-major matrices (OpenGL convention).
#pragma once

#include <cmath>
#include <cstdint>
#include <algorithm>
#include <limits>
#include <array>

namespace strata {

constexpr float PI = 3.14159265358979323846f;
constexpr float TAU = 6.28318530717958647692f;
constexpr float DEG2RAD = PI / 180.0f;
constexpr float RAD2DEG = 180.0f / PI;
constexpr float EPSILON = 1e-6f;

inline float Radians(float d) { return d * DEG2RAD; }
inline float Degrees(float r) { return r * RAD2DEG; }
// Horizontal move direction for a yaw (degrees about +Y; camera forward is -Z at yaw 0).
// fwdIn/rightIn are the signed W-S and D-A inputs. Mirrors the first-person Lua scripts.
inline void ViewMoveXZ(float yawDeg, float fwdIn, float rightIn, float& outX, float& outZ) {
    float c = std::cos(yawDeg * DEG2RAD), s = std::sin(yawDeg * DEG2RAD);
    outX = rightIn * c - fwdIn * s;
    outZ = -rightIn * s - fwdIn * c;
}
template <typename T> inline T Clamp(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }
template <typename T> inline T Saturate(T v) { return Clamp(v, T(0), T(1)); }
template <typename T> inline T Lerp(const T& a, const T& b, float t) { return a + (b - a) * t; }
inline float Sign(float v) { return v < 0.0f ? -1.0f : 1.0f; }

struct Vec2 {
    float x = 0, y = 0;
    Vec2() = default;
    Vec2(float x_, float y_) : x(x_), y(y_) {}
    explicit Vec2(float s) : x(s), y(s) {}
    Vec2 operator+(const Vec2& o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(const Vec2& o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }
    Vec2 operator*(const Vec2& o) const { return {x * o.x, y * o.y}; }
    Vec2 operator/(float s) const { return {x / s, y / s}; }
    Vec2& operator+=(const Vec2& o) { x += o.x; y += o.y; return *this; }
    Vec2& operator-=(const Vec2& o) { x -= o.x; y -= o.y; return *this; }
    Vec2& operator*=(float s) { x *= s; y *= s; return *this; }
    bool operator==(const Vec2& o) const { return x == o.x && y == o.y; }
    float& operator[](int i) { return (&x)[i]; }
    float operator[](int i) const { return (&x)[i]; }
};
inline float Dot(const Vec2& a, const Vec2& b) { return a.x * b.x + a.y * b.y; }
inline float Length(const Vec2& v) { return std::sqrt(Dot(v, v)); }
inline Vec2 Normalize(const Vec2& v) { float l = Length(v); return l > EPSILON ? v / l : Vec2(); }

struct Vec3 {
    float x = 0, y = 0, z = 0;
    Vec3() = default;
    Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    explicit Vec3(float s) : x(s), y(s), z(s) {}
    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator-() const { return {-x, -y, -z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3 operator*(const Vec3& o) const { return {x * o.x, y * o.y, z * o.z}; }
    Vec3 operator/(float s) const { return {x / s, y / s, z / s}; }
    Vec3 operator/(const Vec3& o) const { return {x / o.x, y / o.y, z / o.z}; }
    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    Vec3& operator-=(const Vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    Vec3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
    Vec3& operator/=(float s) { x /= s; y /= s; z /= s; return *this; }
    bool operator==(const Vec3& o) const { return x == o.x && y == o.y && z == o.z; }
    bool operator!=(const Vec3& o) const { return !(*this == o); }
    float& operator[](int i) { return (&x)[i]; }
    float operator[](int i) const { return (&x)[i]; }
};
inline Vec3 operator*(float s, const Vec3& v) { return v * s; }
inline float Dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 Cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float Length(const Vec3& v) { return std::sqrt(Dot(v, v)); }
inline float LengthSq(const Vec3& v) { return Dot(v, v); }
inline Vec3 Normalize(const Vec3& v) { float l = Length(v); return l > EPSILON ? v / l : Vec3(); }
inline Vec3 Lerp(const Vec3& a, const Vec3& b, float t) { return a + (b - a) * t; }
inline Vec3 Abs(const Vec3& v) { return {std::fabs(v.x), std::fabs(v.y), std::fabs(v.z)}; }
inline Vec3 Min(const Vec3& a, const Vec3& b) { return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)}; }
inline Vec3 Max(const Vec3& a, const Vec3& b) { return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)}; }
inline Vec3 Reflect(const Vec3& i, const Vec3& n) { return i - n * (2.0f * Dot(i, n)); }
inline Vec3 Clamp(const Vec3& v, float lo, float hi) { return {Clamp(v.x, lo, hi), Clamp(v.y, lo, hi), Clamp(v.z, lo, hi)}; }
inline Vec3 ProjectOnPlane(const Vec3& v, const Vec3& n) { return v - n * Dot(v, n); }
inline Vec3 Orthogonal(const Vec3& v) {
    Vec3 a = std::fabs(v.x) < 0.9f ? Vec3(1, 0, 0) : Vec3(0, 1, 0);
    return Normalize(Cross(v, a));
}
inline Vec3 SafeNormalize(const Vec3& v, const Vec3& fallback = Vec3(0, 0, -1)) {
    float l = Length(v); return l > 1e-8f ? v / l : fallback;
}

struct Vec4 {
    float x = 0, y = 0, z = 0, w = 0;
    Vec4() = default;
    Vec4(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}
    Vec4(const Vec3& v, float w_) : x(v.x), y(v.y), z(v.z), w(w_) {}
    explicit Vec4(float s) : x(s), y(s), z(s), w(s) {}
    Vec4 operator+(const Vec4& o) const { return {x + o.x, y + o.y, z + o.z, w + o.w}; }
    Vec4 operator-(const Vec4& o) const { return {x - o.x, y - o.y, z - o.z, w - o.w}; }
    Vec4 operator*(float s) const { return {x * s, y * s, z * s, w * s}; }
    Vec4 operator*(const Vec4& o) const { return {x * o.x, y * o.y, z * o.z, w * o.w}; }
    Vec4 operator/(float s) const { return {x / s, y / s, z / s, w / s}; }
    Vec4& operator+=(const Vec4& o) { x += o.x; y += o.y; z += o.z; w += o.w; return *this; }
    float& operator[](int i) { return (&x)[i]; }
    float operator[](int i) const { return (&x)[i]; }
    Vec3 xyz() const { return {x, y, z}; }
};
inline float Dot(const Vec4& a, const Vec4& b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }
inline Vec4 Normalize(const Vec4& v) { float l = std::sqrt(Dot(v, v)); return l > EPSILON ? v / l : Vec4(); }

struct Mat3 {
    // column-major
    float m[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    Mat3() = default;
    static Mat3 FromMat4(const float* m4);
    Vec3 operator*(const Vec3& v) const {
        return {m[0] * v.x + m[3] * v.y + m[6] * v.z,
                m[1] * v.x + m[4] * v.y + m[7] * v.z,
                m[2] * v.x + m[5] * v.y + m[8] * v.z};
    }
};

struct Mat4 {
    // Column-major: m[col * 4 + row]
    float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    Mat4() = default;

    static Mat4 Identity() { return Mat4(); }
    static Mat4 Zero() { Mat4 r; std::fill(std::begin(r.m), std::end(r.m), 0.0f); return r; }
    static Mat4 Translation(const Vec3& t) {
        Mat4 r; r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z; return r;
    }
    static Mat4 Scale(const Vec3& s) {
        Mat4 r; r.m[0] = s.x; r.m[5] = s.y; r.m[10] = s.z; return r;
    }
    static Mat4 RotationX(float radians) {
        Mat4 r; float c = std::cos(radians), s = std::sin(radians);
        r.m[5] = c; r.m[6] = s; r.m[9] = -s; r.m[10] = c; return r;
    }
    static Mat4 RotationY(float radians) {
        Mat4 r; float c = std::cos(radians), s = std::sin(radians);
        r.m[0] = c; r.m[2] = -s; r.m[8] = s; r.m[10] = c; return r;
    }
    static Mat4 RotationZ(float radians) {
        Mat4 r; float c = std::cos(radians), s = std::sin(radians);
        r.m[0] = c; r.m[1] = s; r.m[4] = -s; r.m[5] = c; return r;
    }
    static Mat4 FromQuat(const struct Quat& q);
    static Mat4 TRS(const Vec3& t, const struct Quat& q, const Vec3& s);
    static Mat4 Perspective(float fovYRadians, float aspect, float nearZ, float farZ);
    static Mat4 Ortho(float l, float r, float b, float t, float n, float f);
    static Mat4 LookAt(const Vec3& eye, const Vec3& center, const Vec3& up);

    Mat4 operator*(const Mat4& o) const {
        Mat4 r = Zero();
        for (int c = 0; c < 4; ++c)
            for (int row = 0; row < 4; ++row) {
                float sum = 0;
                for (int k = 0; k < 4; ++k) sum += m[k * 4 + row] * o.m[c * 4 + k];
                r.m[c * 4 + row] = sum;
            }
        return r;
    }
    Vec4 operator*(const Vec4& v) const {
        return {m[0] * v.x + m[4] * v.y + m[8] * v.z + m[12] * v.w,
                m[1] * v.x + m[5] * v.y + m[9] * v.z + m[13] * v.w,
                m[2] * v.x + m[6] * v.y + m[10] * v.z + m[14] * v.w,
                m[3] * v.x + m[7] * v.y + m[11] * v.z + m[15] * v.w};
    }
    Vec3 TransformPoint(const Vec3& p) const {
        Vec4 r = (*this) * Vec4(p, 1.0f);
        if (std::fabs(r.w) > EPSILON) return {r.x / r.w, r.y / r.w, r.z / r.w};
        return {r.x, r.y, r.z};
    }
    Vec3 TransformDir(const Vec3& d) const {
        return {m[0] * d.x + m[4] * d.y + m[8] * d.z,
                m[1] * d.x + m[5] * d.y + m[9] * d.z,
                m[2] * d.x + m[6] * d.y + m[10] * d.z};
    }
    Mat4 Transposed() const {
        Mat4 r;
        for (int c = 0; c < 4; ++c) for (int row = 0; row < 4; ++row) r.m[c * 4 + row] = m[row * 4 + c];
        return r;
    }
    Mat4 Inverse() const;
    Mat3 NormalMatrix() const;
    const float* Data() const { return m; }
    float& At(int col, int row) { return m[col * 4 + row]; }
    float At(int col, int row) const { return m[col * 4 + row]; }
};

struct Quat {
    float w = 1, x = 0, y = 0, z = 0;
    Quat() = default;
    Quat(float w_, float x_, float y_, float z_) : w(w_), x(x_), y(y_), z(z_) {}

    static Quat Identity() { return {}; }
    static Quat FromAxisAngle(const Vec3& axis, float radians) {
        Vec3 a = Normalize(axis);
        float half = radians * 0.5f, s = std::sin(half);
        return {std::cos(half), a.x * s, a.y * s, a.z * s};
    }
    // Euler angles in degrees, applied as yaw (Y) * pitch (X) * roll (Z).
    static Quat FromEuler(const Vec3& degrees) {
        Quat qy = FromAxisAngle({0, 1, 0}, Radians(degrees.y));
        Quat qx = FromAxisAngle({1, 0, 0}, Radians(degrees.x));
        Quat qz = FromAxisAngle({0, 0, 1}, Radians(degrees.z));
        return (qy * qx * qz).Normalized();
    }
    Vec3 ToEulerDegrees() const {
        // Inverse of FromEuler (R = Ry * Rx * Rz): pitch from m12, yaw/roll from the rest.
        float sinx = Clamp(2.0f * (w * x - y * z), -1.0f, 1.0f);
        Vec3 e;
        e.x = std::asin(sinx);
        if (std::fabs(sinx) < 0.99999f) {
            e.y = std::atan2(2.0f * (x * z + w * y), 1.0f - 2.0f * (x * x + y * y));
            e.z = std::atan2(2.0f * (x * y + w * z), 1.0f - 2.0f * (x * x + z * z));
        } else {   // gimbal lock: fold roll into yaw
            e.y = std::atan2(2.0f * (w * y - x * z), 1.0f - 2.0f * (y * y + z * z));
            e.z = 0.0f;
        }
        return {Degrees(e.x), Degrees(e.y), Degrees(e.z)};
    }
    Quat operator*(const Quat& o) const {
        return {w * o.w - x * o.x - y * o.y - z * o.z,
                w * o.x + x * o.w + y * o.z - z * o.y,
                w * o.y - x * o.z + y * o.w + z * o.x,
                w * o.z + x * o.y - y * o.x + z * o.w};
    }
    Vec3 operator*(const Vec3& v) const {
        Vec3 u(x, y, z);
        return u * (2.0f * Dot(u, v)) + v * (w * w - Dot(u, u)) + Cross(u, v) * (2.0f * w);
    }
    Quat Conjugate() const { return {w, -x, -y, -z}; }
    Quat operator*(float s) const { return {w * s, x * s, y * s, z * s}; }
    Quat operator+(const Quat& o) const { return {w + o.w, x + o.x, y + o.y, z + o.z}; }
    float Length() const { return std::sqrt(w * w + x * x + y * y + z * z); }
    Quat Normalized() const { float l = Length(); return l > EPSILON ? (*this) * (1.0f / l) : Quat(); }
    Vec3 Forward() const { return *this * Vec3(0, 0, -1); }
    Vec3 Up() const { return *this * Vec3(0, 1, 0); }
    Vec3 Right() const { return *this * Vec3(1, 0, 0); }
};

inline Quat Normalize(const Quat& q) { return q.Normalized(); }
inline Quat Slerp(const Quat& a, const Quat& b, float t) {
    Quat d = b;
    float dot = a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z;
    if (dot < 0.0f) { d = {-b.w, -b.x, -b.y, -b.z}; dot = -dot; }
    if (dot > 0.9995f) {
        return Quat(a.w + (d.w - a.w) * t, a.x + (d.x - a.x) * t,
                    a.y + (d.y - a.y) * t, a.z + (d.z - a.z) * t).Normalized();
    }
    float theta = std::acos(Clamp(dot, -1.0f, 1.0f));
    float sinTheta = std::sin(theta);
    float wa = std::sin((1.0f - t) * theta) / sinTheta;
    float wb = std::sin(t * theta) / sinTheta;
    return (a * wa) + (d * wb);
}

inline Mat4 Mat4::FromQuat(const Quat& q) {
    Mat4 r;
    float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z;
    float xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z;
    float wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
    r.m[0] = 1 - 2 * (yy + zz); r.m[1] = 2 * (xy + wz);     r.m[2] = 2 * (xz - wy);     r.m[3] = 0;
    r.m[4] = 2 * (xy - wz);     r.m[5] = 1 - 2 * (xx + zz); r.m[6] = 2 * (yz + wx);     r.m[7] = 0;
    r.m[8] = 2 * (xz + wy);     r.m[9] = 2 * (yz - wx);     r.m[10] = 1 - 2 * (xx + yy); r.m[11] = 0;
    r.m[12] = 0; r.m[13] = 0; r.m[14] = 0; r.m[15] = 1;
    return r;
}
inline Mat4 Mat4::TRS(const Vec3& t, const Quat& q, const Vec3& s) {
    Mat4 r = FromQuat(q);
    for (int i = 0; i < 3; ++i) { r.m[i] *= s.x; r.m[4 + i] *= s.y; r.m[8 + i] *= s.z; }
    r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z;
    return r;
}
inline Mat4 Mat4::Perspective(float fovY, float aspect, float nearZ, float farZ) {
    Mat4 r = Zero();
    float f = 1.0f / std::tan(fovY * 0.5f);
    r.m[0] = f / aspect;
    r.m[5] = f;
    r.m[10] = (farZ + nearZ) / (nearZ - farZ);
    r.m[11] = -1.0f;
    r.m[14] = (2.0f * farZ * nearZ) / (nearZ - farZ);
    return r;
}
inline Mat4 Mat4::Ortho(float l, float r_, float b, float t, float n, float f) {
    Mat4 r = Zero();
    r.m[0] = 2.0f / (r_ - l);
    r.m[5] = 2.0f / (t - b);
    r.m[10] = -2.0f / (f - n);
    r.m[12] = -(r_ + l) / (r_ - l);
    r.m[13] = -(t + b) / (t - b);
    r.m[14] = -(f + n) / (f - n);
    r.m[15] = 1.0f;
    return r;
}
inline Mat4 Mat4::LookAt(const Vec3& eye, const Vec3& center, const Vec3& up) {
    Vec3 f = Normalize(center - eye);
    Vec3 s = Normalize(Cross(f, up));
    Vec3 u = Cross(s, f);
    Mat4 r;
    r.m[0] = s.x; r.m[4] = s.y; r.m[8] = s.z;
    r.m[1] = u.x; r.m[5] = u.y; r.m[9] = u.z;
    r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z;
    r.m[12] = -Dot(s, eye); r.m[13] = -Dot(u, eye); r.m[14] = Dot(f, eye);
    return r;
}
inline Mat4 Mat4::Inverse() const {
    const float* a = m;
    float inv[16];
    inv[0] = a[5] * a[10] * a[15] - a[5] * a[11] * a[14] - a[9] * a[6] * a[15] + a[9] * a[7] * a[14] + a[13] * a[6] * a[11] - a[13] * a[7] * a[10];
    inv[4] = -a[4] * a[10] * a[15] + a[4] * a[11] * a[14] + a[8] * a[6] * a[15] - a[8] * a[7] * a[14] - a[12] * a[6] * a[11] + a[12] * a[7] * a[10];
    inv[8] = a[4] * a[9] * a[15] - a[4] * a[11] * a[13] - a[8] * a[5] * a[15] + a[8] * a[7] * a[13] + a[12] * a[5] * a[11] - a[12] * a[7] * a[9];
    inv[12] = -a[4] * a[9] * a[14] + a[4] * a[10] * a[13] + a[8] * a[5] * a[14] - a[8] * a[6] * a[13] - a[12] * a[5] * a[10] + a[12] * a[6] * a[9];
    inv[1] = -a[1] * a[10] * a[15] + a[1] * a[11] * a[14] + a[9] * a[2] * a[15] - a[9] * a[3] * a[14] - a[13] * a[2] * a[11] + a[13] * a[3] * a[10];
    inv[5] = a[0] * a[10] * a[15] - a[0] * a[11] * a[14] - a[8] * a[2] * a[15] + a[8] * a[3] * a[14] + a[12] * a[2] * a[11] - a[12] * a[3] * a[10];
    inv[9] = -a[0] * a[9] * a[15] + a[0] * a[11] * a[13] + a[8] * a[1] * a[15] - a[8] * a[3] * a[13] - a[12] * a[1] * a[11] + a[12] * a[3] * a[9];
    inv[13] = a[0] * a[9] * a[14] - a[0] * a[10] * a[13] - a[8] * a[1] * a[14] + a[8] * a[2] * a[13] + a[12] * a[1] * a[10] - a[12] * a[2] * a[9];
    inv[2] = a[1] * a[6] * a[15] - a[1] * a[7] * a[14] - a[5] * a[2] * a[15] + a[5] * a[3] * a[14] + a[13] * a[2] * a[7] - a[13] * a[3] * a[6];
    inv[6] = -a[0] * a[6] * a[15] + a[0] * a[7] * a[14] + a[4] * a[2] * a[15] - a[4] * a[3] * a[14] - a[12] * a[2] * a[7] + a[12] * a[3] * a[6];
    inv[10] = a[0] * a[5] * a[15] - a[0] * a[7] * a[13] - a[4] * a[1] * a[15] + a[4] * a[3] * a[13] + a[12] * a[1] * a[7] - a[12] * a[3] * a[5];
    inv[14] = -a[0] * a[5] * a[14] + a[0] * a[6] * a[13] + a[4] * a[1] * a[14] - a[4] * a[2] * a[13] - a[12] * a[1] * a[6] + a[12] * a[2] * a[5];
    inv[3] = -a[1] * a[6] * a[11] + a[1] * a[7] * a[10] + a[5] * a[2] * a[11] - a[5] * a[3] * a[10] - a[9] * a[2] * a[7] + a[9] * a[3] * a[6];
    inv[7] = a[0] * a[6] * a[11] - a[0] * a[7] * a[10] - a[4] * a[2] * a[11] + a[4] * a[3] * a[10] + a[8] * a[2] * a[7] - a[8] * a[3] * a[6];
    inv[11] = -a[0] * a[5] * a[11] + a[0] * a[7] * a[9] + a[4] * a[1] * a[11] - a[4] * a[3] * a[9] - a[8] * a[1] * a[7] + a[8] * a[3] * a[5];
    inv[15] = a[0] * a[5] * a[10] - a[0] * a[6] * a[9] - a[4] * a[1] * a[10] + a[4] * a[2] * a[9] + a[8] * a[1] * a[6] - a[8] * a[2] * a[5];
    float det = a[0] * inv[0] + a[1] * inv[4] + a[2] * inv[8] + a[3] * inv[12];
    Mat4 r;
    if (std::fabs(det) < 1e-12f) return r;
    det = 1.0f / det;
    for (int i = 0; i < 16; ++i) r.m[i] = inv[i] * det;
    return r;
}
inline Mat3 Mat4::NormalMatrix() const {
    Mat4 invT = Inverse().Transposed();
    Mat3 r;
    for (int c = 0; c < 3; ++c) for (int row = 0; row < 3; ++row) r.m[c * 3 + row] = invT.m[c * 4 + row];
    return r;
}
inline Mat3 Mat3::FromMat4(const float* m4) {
    Mat3 r;
    for (int c = 0; c < 3; ++c) for (int row = 0; row < 3; ++row) r.m[c * 3 + row] = m4[c * 4 + row];
    return r;
}

struct Ray {
    Vec3 origin;
    Vec3 direction;
    Ray() : direction(0, 0, -1) {}
    Ray(const Vec3& o, const Vec3& d) : origin(o), direction(Normalize(d)) {}
    Vec3 At(float t) const { return origin + direction * t; }
};

struct AABB {
    Vec3 min = Vec3(std::numeric_limits<float>::max());
    Vec3 max = Vec3(-std::numeric_limits<float>::max());
    AABB() = default;
    AABB(const Vec3& mn, const Vec3& mx) : min(mn), max(mx) {}
    void Expand(const Vec3& p) { min = Min(min, p); max = Max(max, p); }
    void Expand(const AABB& b) { min = Min(min, b.min); max = Max(max, b.max); }
    Vec3 Center() const { return (min + max) * 0.5f; }
    Vec3 Extents() const { return (max - min) * 0.5f; }
    Vec3 Size() const { return max - min; }
    bool Valid() const { return max.x >= min.x && max.y >= min.y && max.z >= min.z; }
    bool Contains(const Vec3& p) const {
        return p.x >= min.x && p.x <= max.x && p.y >= min.y && p.y <= max.y && p.z >= min.z && p.z <= max.z;
    }
    bool Intersects(const AABB& o) const {
        return min.x <= o.max.x && max.x >= o.min.x && min.y <= o.max.y && max.y >= o.min.y &&
               min.z <= o.max.z && max.z >= o.min.z;
    }
    AABB Transformed(const Mat4& m) const {
        AABB r;
        if (!Valid() || (min.x > max.x)) return r;
        for (int i = 0; i < 8; ++i) {
            Vec3 p((i & 1) ? max.x : min.x, (i & 2) ? max.y : min.y, (i & 4) ? max.z : min.z);
            r.Expand(m.TransformPoint(p));
        }
        return r;
    }
};

inline bool RayAABB(const Ray& r, const AABB& box, float& tNear, float& tFar) {
    float tmin = 0.0f, tmax = std::numeric_limits<float>::max();
    for (int i = 0; i < 3; ++i) {
        if (std::fabs(r.direction[i]) < 1e-8f) {
            if (r.origin[i] < box.min[i] || r.origin[i] > box.max[i]) return false;
        } else {
            float invD = 1.0f / r.direction[i];
            float t0 = (box.min[i] - r.origin[i]) * invD;
            float t1 = (box.max[i] - r.origin[i]) * invD;
            if (t0 > t1) std::swap(t0, t1);
            tmin = std::max(tmin, t0);
            tmax = std::min(tmax, t1);
            if (tmax < tmin) return false;
        }
    }
    tNear = tmin; tFar = tmax;
    return true;
}

inline bool RayTriangle(const Ray& r, const Vec3& v0, const Vec3& v1, const Vec3& v2,
                        float& t, float* u = nullptr, float* v = nullptr) {
    Vec3 e1 = v1 - v0, e2 = v2 - v0, p = Cross(r.direction, e2);
    float det = Dot(e1, p);
    if (std::fabs(det) < 1e-8f) return false;
    float invDet = 1.0f / det;
    Vec3 tv = r.origin - v0;
    float uu = Dot(tv, p) * invDet;
    if (uu < 0.0f || uu > 1.0f) return false;
    Vec3 q = Cross(tv, e1);
    float vv = Dot(r.direction, q) * invDet;
    if (vv < 0.0f || uu + vv > 1.0f) return false;
    t = Dot(e2, q) * invDet;
    if (u) *u = uu;
    if (v) *v = vv;
    return t > 0.0f;
}

struct Plane {
    Vec3 normal = {0, 1, 0};
    float d = 0.0f;
    Plane() = default;
    Plane(const Vec3& n, float d_) : normal(n), d(d_) {}
    static Plane FromPointNormal(const Vec3& p, const Vec3& n) {
        Vec3 nn = Normalize(n);
        return {nn, -Dot(nn, p)};
    }
    float Distance(const Vec3& p) const { return Dot(normal, p) + d; }
};

struct Frustum {
    Plane planes[6];
    static Frustum FromMatrix(const Mat4& m) {
        // Gribb-Hartmann extraction, column-major.
        Frustum f;
        const float* a = m.m;
        auto set = [&](int i, float x, float y, float z, float w) {
            f.planes[i] = Plane({x, y, z}, w);
            float l = Length(f.planes[i].normal);
            if (l > EPSILON) { f.planes[i].normal /= l; f.planes[i].d /= l; }
        };
        set(0, a[3] + a[0], a[7] + a[4], a[11] + a[8], a[15] + a[12]);
        set(1, a[3] - a[0], a[7] - a[4], a[11] - a[8], a[15] - a[12]);
        set(2, a[3] + a[1], a[7] + a[5], a[11] + a[9], a[15] + a[13]);
        set(3, a[3] - a[1], a[7] - a[5], a[11] - a[9], a[15] - a[13]);
        set(4, a[3] + a[2], a[7] + a[6], a[11] + a[10], a[15] + a[14]);
        set(5, a[3] - a[2], a[7] - a[6], a[11] - a[10], a[15] - a[14]);
        return f;
    }
    bool Intersects(const AABB& box) const {
        for (const auto& p : planes) {
            Vec3 positive(p.normal.x >= 0 ? box.max.x : box.min.x,
                          p.normal.y >= 0 ? box.max.y : box.min.y,
                          p.normal.z >= 0 ? box.max.z : box.min.z);
            if (p.Distance(positive) < 0.0f) return false;
        }
        return true;
    }
};

inline Vec3 QuatToDirection(float pitchDeg, float yawDeg) {
    float p = Radians(pitchDeg), y = Radians(yawDeg);
    return {std::cos(p) * std::cos(y), std::sin(p), std::cos(p) * std::sin(y)};
}

// --- Scale-drag helpers (used by the editor scale gizmo) ---------------------
// Ratio newExtent/extent0 for a drag of `delta` world units along the dragged
// axis. The new extent never collapses below 0.01 and, when `snapStep` > 0, is
// rounded to the grid (but not below one step).
inline float ScaleDragRatio(float extent0, float delta, float snapStep) {
    extent0 = std::max(extent0, 1e-4f);
    float e = std::max(0.01f, extent0 + delta);
    if (snapStep > 0.0f) e = std::max(snapStep, std::round(e / snapStep) * snapStep);
    return e / extent0;
}

// Multiplies all three components by `ratio` (uniform scale about the pivot),
// clamping the ratio so no component falls below `minScale`. Preserves
// proportions even at the clamp.
inline Vec3 UniformScaleFrom(const Vec3& start, float ratio, float minScale = 1e-4f) {
    float smallest = std::max(std::min({std::fabs(start.x), std::fabs(start.y), std::fabs(start.z)}), 1e-6f);
    ratio = std::max(ratio, minScale / smallest);
    return {start.x * ratio, start.y * ratio, start.z * ratio};
}

} // namespace strata
