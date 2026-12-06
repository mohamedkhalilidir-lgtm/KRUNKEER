#pragma once
//
// features/radar/RadarPanel.h
//
// Top-down radar: converts world positions to radar-local 2D blips.
//

#include "core/Config.h"
#include "core/Math.h"
#include "data/MockGameFeed.h"
#include "features/esp/EspRenderer.h"

namespace krk::features::radar {

using core::Vec2;
using core::Vec3;

Vec2 worldToRadar(Vec3 p, Vec3 camPos, float camYaw,
                  Vec2 origin, float radiusPx,
                  float worldRange, bool rotate) noexcept;

void render(const data::MockGameFeed& feed,
            const esp::CameraState& cam,
            const core::RadarSettings& s,
            ImDrawList* target = nullptr) noexcept;

} // namespace krk::features::radar
