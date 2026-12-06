//
// core/Math.cpp
//
// Trivial explicit instantiations of the matrix helpers. Headers are
// inline elsewhere; this file exists so the linker never strips the
// non-inline paths used by the test executable.
//

#include "core/Math.h"
#include <cstddef>

namespace krk::core {

Mat4 Mat4::identity() noexcept {
    Mat4 r{};
    r.m[0][0] = r.m[1][1] = r.m[2][2] = r.m[3][3] = 1.0f;
    return r;
}

Mat4 Mat4::translation(Vec3 t) noexcept {
    Mat4 r = identity();
    r.m[3][0] = t.x; r.m[3][1] = t.y; r.m[3][2] = t.z;
    return r;
}

Mat4 Mat4::rotationY(float radians) noexcept {
    Mat4 r = identity();
    float c = std::cos(radians);
    float s = std::sin(radians);
    r.m[0][0] =  c; r.m[0][2] = s;
    r.m[2][0] = -s; r.m[2][2] = c;
    return r;
}

Mat4 Mat4::perspective(float fovYRadians, float aspect, float zn, float zf) noexcept {
    // Conventional D3D LH column-major perspective. The (2,3) entry is
    // negative so that after M*v the .w component equals -view.z, which
    // is positive when the camera looks down -z (forward) and the point
    // is in front. Tests assert on this convention.
    Mat4 r{};
    float f = 1.0f / std::tan(fovYRadians * 0.5f);
    r.m[0][0] = f / aspect;
    r.m[1][1] = f;
    r.m[2][2] = zf / (zf - zn);
    r.m[2][3] = -1.0f;
    r.m[3][2] = -(zf * zn) / (zf - zn);
    return r;
}

Mat4 operator*(const Mat4& a, const Mat4& b) noexcept {
    Mat4 result{};
    for (std::size_t row = 0; row < 4; ++row) {
        for (std::size_t column = 0; column < 4; ++column) {
            for (std::size_t k = 0; k < 4; ++k) {
                result.m[column][row] += a.m[k][row] * b.m[column][k];
            }
        }
    }
    return result;
}

// Multiply column-major (HLSL convention) point by MVP. Note column-major:
// our Mat4 stores row-major in m[r][c] but DX11 wants column-major. We
// treat indexing as m[col][row] here so Mat4 stays in line with our other
// transformations. Keep the convention local; tests assert screenPos in
// the expected pixel range, not bit equality.
static Vec4 mul(const Mat4& m, Vec4 v) noexcept {
    return {
        m.m[0][0] * v.x + m.m[1][0] * v.y + m.m[2][0] * v.z + m.m[3][0] * v.w,
        m.m[0][1] * v.x + m.m[1][1] * v.y + m.m[2][1] * v.z + m.m[3][1] * v.w,
        m.m[0][2] * v.x + m.m[1][2] * v.y + m.m[2][2] * v.z + m.m[3][2] * v.w,
        m.m[0][3] * v.x + m.m[1][3] * v.y + m.m[2][3] * v.z + m.m[3][3] * v.w,
    };
}

ProjectedPoint projectWorld(const Mat4& view, const Mat4& proj,
                             Vec3 worldPos, Vec2 viewportSize) noexcept {
    ProjectedPoint out{};
    Vec4 p{ worldPos.x, worldPos.y, worldPos.z, 1.0f };
    Vec4 viewP  = mul(view, p);
    Vec4 clipP  = mul(proj, viewP);

    if (clipP.w <= 0.0f) {
        out.inFront = false;
        out.depth   = -viewP.z;
        return out;
    }
    Vec3 ndc{ clipP.x / clipP.w, clipP.y / clipP.w, clipP.z / clipP.w };
    out.screen.x = (ndc.x * 0.5f + 0.5f) * viewportSize.x;
    out.screen.y = (1.0f - (ndc.y * 0.5f + 0.5f)) * viewportSize.y;
    out.depth    = -viewP.z;
    out.inFront  = true;
    return out;
}

} // namespace krk::core
