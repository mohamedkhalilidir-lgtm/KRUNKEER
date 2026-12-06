// Overlay layout: the ESP preview FOV radius must stay inside valid clamp
// bounds for every canvas size, including ones below the 12 px floor.

#include "TestHarness.h"
#include "features/overlay/OverlayLayout.h"

using namespace krk::features::overlay;

KRK_TEST(OverlayLayout_FovRadiusKeepsValidBounds) {
    const float sizes[] = { 0.0f, 1.0f, 10.0f, 28.0f, 29.0f, 100.0f, 640.0f, 1920.0f };
    for (float w : sizes) {
        for (float h : sizes) {
            const float r = previewFovRadius(120.0f, w, h);
            const float upper = std::max(kMinFovRadius, std::min(w, h) * 0.42f);
            KRK_REQUIRE(r >= kMinFovRadius);
            KRK_REQUIRE(r <= upper);
        }
    }
}

KRK_TEST(OverlayLayout_FovRadiusMatchesOriginalScale) {
    // Normal canvases keep the exact value the previous expression produced.
    KRK_REQUIRE_NEAR(previewFovRadius(600.0f, 1000.0f, 500.0f), 500.0f * 0.42f, 0.001f);
    KRK_REQUIRE_NEAR(previewFovRadius(300.0f, 1000.0f, 500.0f), 0.5f * 500.0f * 0.42f, 0.001f);
}

KRK_TEST(OverlayLayout_CanvasNeedsPositiveSize) {
    KRK_REQUIRE(!isDrawableCanvas(0.0f, 200.0f));
    KRK_REQUIRE(!isDrawableCanvas(200.0f, 0.0f));
    KRK_REQUIRE(!isDrawableCanvas(-1.0f, 200.0f));
    KRK_REQUIRE(isDrawableCanvas(1.0f, 1.0f));
}
