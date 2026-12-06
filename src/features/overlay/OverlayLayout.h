#pragma once
//
// features/overlay/OverlayLayout.h
//
// Pure layout math shared by the overlay panels. Deliberately free of ImGui so
// the bounds can be exercised by the headless synthetic test suite.
//

#include <algorithm>

namespace krk::features::overlay {

// Floor for the ESP preview FOV circle, in pixels.
inline constexpr float kMinFovRadius = 12.0f;

// Radius of the FOV circle drawn on the ESP preview. Scales with the smaller
// canvas dimension, clamped to [kMinFovRadius, 42% of that dimension].
//
// The upper bound is itself floored at kMinFovRadius: on a canvas smaller than
// ~29 px the raw 42% bound drops below the floor, which would make
// std::clamp(lo > hi) undefined behaviour.
inline float previewFovRadius(float fovPixels, float width, float height) noexcept {
    const float minDim = std::min(width, height);
    const float upper  = std::max(kMinFovRadius, minDim * 0.42f);
    return std::clamp(fovPixels / 600.0f * minDim * 0.42f, kMinFovRadius, upper);
}

// A canvas is only drawable when both dimensions are positive; ImGui's
// InvisibleButton asserts on a zero size.
inline bool isDrawableCanvas(float width, float height) noexcept {
    return width > 0.0f && height > 0.0f;
}

} // namespace krk::features::overlay
