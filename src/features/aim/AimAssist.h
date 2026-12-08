#pragma once
//
// features/aim/AimAssist.h
//
// FOV-circle render, target picking and aim-smoothing math.
// All math is pure functions over Vec2 / Vec3 / Player; nothing here
// injects input, sends packets, or performs any action outside the host.
//

#include "core/Config.h"
#include "data/MockGameFeed.h"
#include "features/esp/EspRenderer.h"
#include <optional>

namespace krk::features::aim {

using core::Vec2;
using core::Vec3;

struct Target {
    Vec2  screenPos = {};
    float distance  = 0.0f;
    std::uint32_t playerId = 0;
    float          score    = 0.0f;  // higher = better
};

std::optional<Target> pickTarget(const data::MockGameFeed& feed,
                                  const esp::CameraState& cam,
                                  const core::AimSettings& s,
                                  Vec2 cursor) noexcept;

// Apply exponential smoothing toward the target.
Vec2 smoothed(Vec2 current, Vec2 target, float smoothing, float dt) noexcept;

void renderFovCircle(const core::AimSettings& s, Vec2 cursor,
                     ImDrawList* target = nullptr) noexcept;

// For a configured aim assist, demonstrate the simulated delta movement.
void renderAimTrace(const std::optional<Target>& t, Vec2 cursor, Vec2 smoothedPoint,
                    ImDrawList* target = nullptr) noexcept;

} // namespace krk::features::aim
