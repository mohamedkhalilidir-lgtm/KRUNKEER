#pragma once
//
// features/esp/EspRenderer.h
//
// ESP orchestration. Composes box, name, distance, skeleton and health;
// owns nothing — just walks the feed and projects to screen.
//

#include "core/Config.h"
#include "core/Math.h"
#include "data/MockGameFeed.h"
#include <array>
#include <imgui.h>
#include <string>
#include <vector>

namespace krk::features::esp {

using core::Vec2;
using core::Vec3;

struct Layout {
    Vec2 topLeft = {};
    Vec2 botRight = {};
    bool valid = false;
};

struct EspFrame {
    struct BoneScreen { Vec2 screen = {}; bool visible = false; };
    // Player id  -> projected screen rect plus per-bone screen points.
    struct Item {
        std::uint32_t id = 0;
        Layout layout;
        float distance = 0.0f;
        Vec3  head = {};
        Vec3  feet = {};
        float health01 = 1.0f;
        std::string name;
        std::array<BoneScreen, 6> bones{};
    };
    std::vector<Item> visible;
};

struct CameraState {
    Vec3  pos       = {};
    float yawRad    = 0.0f;
    float pitchRad  = 0.0f;
    float fovYRadians = 1.0f; // 60 deg vert
    float aspect     = 16.0f / 9.0f;
    float zn = 0.1f;
    float zf = 500.0f;
};

EspFrame build(const data::MockGameFeed& feed,
               const CameraState& cam,
               const core::EspSettings& s,
               Vec2 viewport);

// `target` lets the host route the live pass behind the settings shell; by
// default the pass paints over everything, which is what an in-game overlay
// wants when no shell is open.
void render(const EspFrame& frame, const core::EspSettings& s,
            ImDrawList* target = nullptr) noexcept;

} // namespace krk::features::esp
