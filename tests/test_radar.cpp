// Radar: world-to-radar projection must clamp at range edge and rotate with camera.

#include "TestHarness.h"
#include "core/Math.h"
#include "features/radar/RadarPanel.h"
#include <cmath>

using namespace krk::features::radar;

KRK_TEST(Radar_ClampsAtRange) {
    Vec3 camPos{ 0, 0, 0 };
    Vec2 origin{ 100, 100 };
    float radiusPx = 64;
    float worldRange = 50;
    bool rotate = false;
    Vec3 far{ worldRange * 4.0f, 0, 0 }; // way outside range
    Vec2 p = worldToRadar(far, camPos, 0.0f, origin, radiusPx, worldRange, rotate);
    KRK_REQUIRE_NEAR(p.x, origin.x + radiusPx, 1e-3);
    KRK_REQUIRE_NEAR(p.y, origin.y, 1e-3);
}

KRK_TEST(Radar_RotatesWithCamera) {
    Vec3 camPos{ 0, 0, 0 };
    Vec2 origin{ 0, 0 };
    float radiusPx = 100;
    float worldRange = 10;
    bool rotate = true;
    // A target due east (5m), 5m short of the radar's full-world reach.
    Vec3 east{ 5.0f, 0.0f, 0.0f };
    // At yaw=0 (forward=east) the east target sits 5m "right" of the player
    //   on the radar; that's 0.5 reach of 10m at 100px radius = 50px right.
    Vec2 a = worldToRadar(east, camPos, 0.0f,   origin, radiusPx, worldRange, rotate);
    KRK_REQUIRE_NEAR(a.x,  50.0f, 1e-3);
    KRK_REQUIRE_NEAR(a.y,   0.0f, 1e-3);

    // At yaw=π/2 the player faces north. East is now behind (rotated to -z),
    //   appearing below the radar center, again at half reach.
    Vec2 b = worldToRadar(east, camPos, krk::core::kHalfPi, origin, radiusPx, worldRange, rotate);
    KRK_REQUIRE_NEAR(b.x,   0.0f, 1e-3);
    KRK_REQUIRE_NEAR(b.y,  50.0f, 1e-3);
}

KRK_TEST(Radar_ZeroRangeReturnsCenter) {
    const Vec2 origin{ 12.0f, 34.0f };
    const Vec2 p = worldToRadar(Vec3{ 5.0f, 0.0f, 0.0f }, Vec3{}, 0.0f,
                                origin, 64.0f, 0.0f, false);
    KRK_REQUIRE_NEAR(p.x, origin.x, 1e-4);
    KRK_REQUIRE_NEAR(p.y, origin.y, 1e-4);
}
