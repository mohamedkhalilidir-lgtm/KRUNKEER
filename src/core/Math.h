#pragma once
//
// core/Math.h
//
// Header-only math layer shared across renderer, ESP, aim, radar.
// Treats all angles as radians. Vector ops are SIMD-agnostic; the
// linear-algebra we need is too small to warrant Eigen for this scope.
//

#include <cmath>
#include <cstdint>
#include <algorithm>
#include <numbers>

namespace krk::core {

constexpr float kPi        = 3.14159265358979323846f;
constexpr float kTwoPi     = 2.0f * kPi;
constexpr float kHalfPi    = kPi * 0.5f;
constexpr float kRadiansPerDegree = kPi / 180.0f;
constexpr float kDegreesPerRadian = 180.0f / kPi;

struct Vec2 { float x = 0.0f; float y = 0.0f; };
struct Vec3 { float x = 0.0f; float y = 0.0f; float z = 0.0f; };
struct Vec4 { float x = 0.0f; float y = 0.0f; float z = 0.0f; float w = 0.0f; };

struct Mat4 {
    float m[4][4] = {};
    static Mat4 identity() noexcept;
    static Mat4 translation(Vec3 t) noexcept;
    static Mat4 rotationY(float radians) noexcept;
    static Mat4 perspective(float fovYRadians, float aspect, float zn, float zf) noexcept;
};

Mat4 operator*(const Mat4& a, const Mat4& b) noexcept;

inline float degToRad(float d) noexcept { return d * kRadiansPerDegree; }
inline float radToDeg(float r) noexcept { return r * kDegreesPerRadian; }

inline Vec2  operator+(Vec2 a, Vec2 b) noexcept { return { a.x + b.x, a.y + b.y }; }
inline Vec2  operator-(Vec2 a, Vec2 b) noexcept { return { a.x - b.x, a.y - b.y }; }
inline Vec2  operator*(Vec2 a, float s) noexcept { return { a.x * s, a.y * s }; }
inline Vec3  operator+(Vec3 a, Vec3 b) noexcept { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline Vec3  operator-(Vec3 a, Vec3 b) noexcept { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline Vec3  operator*(Vec3 a, float s) noexcept { return { a.x * s, a.y * s, a.z * s }; }

inline float dot(Vec2 a, Vec2 b) noexcept { return a.x * b.x + a.y * b.y; }
inline float dot(Vec3 a, Vec3 b) noexcept { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float lengthSq(Vec2 v) noexcept   { return dot(v, v); }
inline float lengthSq(Vec3 v) noexcept   { return dot(v, v); }
inline float length(Vec2 v) noexcept     { return std::sqrt(lengthSq(v)); }
inline float length(Vec3 v) noexcept     { return std::sqrt(lengthSq(v)); }

inline Vec2 normalize(Vec2 v) noexcept {
    float l = length(v);
    return l > 0.0f ? Vec2{ v.x / l, v.y / l } : Vec2{};
}
inline Vec3 normalize(Vec3 v) noexcept {
    float l = length(v);
    return l > 0.0f ? Vec3{ v.x / l, v.y / l, v.z / l } : Vec3{};
}

inline Vec2 lerp(Vec2 a, Vec2 b, float t) noexcept {
    return { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t };
}

inline float clamp(float v, float lo, float hi) noexcept {
    return std::clamp(v, lo, hi);
}

inline float angleBetween(Vec2 a, Vec2 b) noexcept {
    float la = length(a);
    float lb = length(b);
    if (la <= 0.0f || lb <= 0.0f) return 0.0f;
    float c = clamp(dot(a, b) / (la * lb), -1.0f, 1.0f);
    return std::acos(c);
}

// View->Clip projection of a world point. Returns true if in front of the
// camera. Otherwise out.z is a hint (z<w means behind) and screen values
// are not used. Output screen values are in pixels (origin top-left).
struct ProjectedPoint {
    Vec2  screen = {};
    float depth  = 0.0f;   // distance from camera plane, positive in front
    bool  inFront = false;
};

ProjectedPoint projectWorld(const Mat4& view, const Mat4& proj,
                             Vec3 worldPos, Vec2 viewportSize) noexcept;

// Convert camera-space yaw/pitch (radians) to a forward unit vector.
inline Vec3 forwardFromAngles(float yawRad, float pitchRad) noexcept {
    float cp = std::cos(pitchRad);
    return { cp * std::cos(yawRad), cp * std::sin(yawRad), -std::sin(pitchRad) };
}

} // namespace krk::core
