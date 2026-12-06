// Math: vectors, matrix basics, projection in front of / behind camera.

#include "TestHarness.h"
#include "core/Math.h"
#include <cmath>

using namespace krk::core;

KRK_TEST(Math_VecOps) {
    Vec3 a{ 1.0f, 2.0f, 3.0f };
    Vec3 b{ 4.0f, 5.0f, 6.0f };
    Vec3 c = a + b;
    KRK_REQUIRE_EQ(c.x, 5.0f);
    KRK_REQUIRE_EQ(c.y, 7.0f);
    KRK_REQUIRE_EQ(c.z, 9.0f);
    KRK_REQUIRE_NEAR(dot(a, b), 1*4+2*5+3*6, 1e-4);
}

KRK_TEST(Math_AngleBetween) {
    Vec2 fwd { 1.0f, 0.0f };
    Vec2 right { 0.0f, 1.0f };
    KRK_REQUIRE_NEAR(angleBetween(fwd, fwd), 0.0f, 1e-4);
    KRK_REQUIRE_NEAR(angleBetween(fwd, right), kHalfPi, 1e-4);
}

KRK_TEST(Math_ForwardFromAngles) {
    // yaw 0, pitch 0 -> forward = (1, 0, 0); see forwardFromAngles impl.
    auto f0 = forwardFromAngles(0.0f, 0.0f);
    KRK_REQUIRE_NEAR(f0.x, 1.0f, 1e-4);
    KRK_REQUIRE_NEAR(f0.y, 0.0f, 1e-4);
    KRK_REQUIRE_NEAR(f0.z, 0.0f, 1e-4);
}

KRK_TEST(Math_ProjectInFront) {
    Mat4 view = Mat4::identity();
    Mat4 proj = Mat4::perspective(degToRad(70.0f), 16.0f / 9.0f, 0.1f, 100.0f);
    Vec2 vp{ 1280.0f, 720.0f };
    // Place world point in front of camera (-z in view space).
    auto p = projectWorld(view, proj, Vec3{0, 0, -5}, vp);
    KRK_REQUIRE(p.inFront);
    KRK_REQUIRE_NEAR(p.screen.x, 640.0f, 1.0f);
    KRK_REQUIRE_NEAR(p.screen.y, 360.0f, 1.0f);
}

KRK_TEST(Math_ProjectBehind) {
    Mat4 view = Mat4::identity();
    Mat4 proj = Mat4::perspective(degToRad(70.0f), 16.0f/9.0f, 0.1f, 100.0f);
    Vec2 vp{ 1280.0f, 720.0f };
    auto p = projectWorld(view, proj, Vec3{0, 0, 5}, vp);
    KRK_REQUIRE(!p.inFront);
}

KRK_TEST(Math_ProjectSyntheticForwardAxis) {
    Mat4 view = Mat4::rotationY(-kHalfPi);
    Mat4 proj = Mat4::perspective(degToRad(70.0f), 16.0f / 9.0f, 0.1f, 100.0f);
    const auto p = projectWorld(view, proj, Vec3{ 5.0f, 0.0f, 0.0f }, Vec2{ 1280.0f, 720.0f });
    KRK_REQUIRE(p.inFront);
    KRK_REQUIRE_NEAR(p.screen.x, 640.0f, 1.0f);
    KRK_REQUIRE_NEAR(p.screen.y, 360.0f, 1.0f);
}
