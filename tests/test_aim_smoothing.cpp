// Aim smoothing: exponential filter must converge to target and reach it
// within a tolerance after a few iterations.

#include "TestHarness.h"
#include "core/Math.h"
#include "features/aim/AimAssist.h"
#include <cmath>

using namespace krk::features::aim;

KRK_TEST(Smoothing_Converges) {
    Vec2 cur{ 0.0f, 0.0f };
    Vec2 tgt{ 100.0f, 100.0f };
    for (int i = 0; i < 400; ++i) {
        cur = smoothed(cur, tgt, 8.0f, 1.0f / 240.0f);
    }
    KRK_REQUIRE_NEAR(cur.x, 100.0f, 1.0f);
    KRK_REQUIRE_NEAR(cur.y, 100.0f, 1.0f);
}

KRK_TEST(Smoothing_NoOpZeroSmoothing) {
    Vec2 cur{ 5.0f, 6.0f };
    Vec2 cur2 = smoothed(cur, Vec2{ 99.0f, 99.0f }, 0.0f, 1.0f);
    KRK_REQUIRE_EQ(cur2.x, 99.0f);
    KRK_REQUIRE_EQ(cur2.y, 99.0f);
}

KRK_TEST(Smoothing_StaysInsideSegment) {
    Vec2 a{ 0, 0 }, b{ 100, 0 };
    for (float t = 0.0f; t < 1.0f; t += 0.05f) {
        Vec2 mid = smoothed(a, b, 1.0f, t);
        KRK_REQUIRE(mid.x >= 0.0f - 1e-3);
        KRK_REQUIRE(mid.x <= 100.0f + 1e-3);
    }
}
