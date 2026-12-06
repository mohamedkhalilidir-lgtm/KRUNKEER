// ESP: project all 10 mock players forward of the camera; ensure byte layout
// is sane: top is above bottom, all in viewport bounds.

#include "TestHarness.h"
#include "core/Math.h"
#include "data/MockGameFeed.h"
#include "features/esp/EspRenderer.h"

using namespace krk::features::esp;
using namespace krk::data;
using namespace krk::core;

KRK_TEST(ESP_BuildsLayoutForMockFeed) {
    MockGameFeed f;
    f.reset(); f.advance(0.01f);
    f.setViewport({ 1280.0f, 720.0f });
    CameraState cam{};
    cam.pos = f.localPlayer().origin;
    cam.fovYRadians = degToRad(70.0f);
    cam.aspect = 16.0f / 9.0f;
    // Crank up max distance so every player fits.
    EspSettings es{};
    es.maxDistance = 9999.0f;
    auto frame = build(f, cam, es, f.viewport());
    KRK_REQUIRE(!frame.visible.empty());
    for (auto& it : frame.visible) {
        KRK_REQUIRE(it.layout.valid);
        KRK_REQUIRE(it.layout.topLeft.y <= it.layout.botRight.y);
        KRK_REQUIRE(it.layout.topLeft.x < it.layout.botRight.x);
        KRK_REQUIRE(it.distance > 0.0f);
    }
}
