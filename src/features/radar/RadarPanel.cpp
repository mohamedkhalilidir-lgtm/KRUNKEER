#include "features/radar/RadarPanel.h"
#include "ui/Theme.h"
#include <algorithm>
#include <cmath>
#include <imgui.h>

namespace krk::features::radar {

Vec2 worldToRadar(Vec3 p, Vec3 camPos, float camYaw,
                  Vec2 origin, float radiusPx,
                  float worldRange, bool rotate) noexcept {
    if (!std::isfinite(worldRange) || worldRange <= 0.0f ||
        !std::isfinite(radiusPx)) {
        return origin;
    }
    // Vector from camera to player in world.
    Vec3 d{ p.x - camPos.x, 0.0f, p.z - camPos.z };
    if (rotate) {
        // Rotate so +z (forward) maps to +up.
        float c = std::cos(-camYaw);
        float si = std::sin(-camYaw);
        float nx =  c * d.x - si * d.z;
        float nz =  si * d.x + c * d.z;
        d = { nx, 0.0f, nz };
    }
    float len = std::sqrt(d.x * d.x + d.z * d.z);
    float clamped = std::min(len, worldRange);
    float k = clamped / worldRange;          // 0..1
    float nx = (len > 0.0f) ? (d.x / len) : 0.0f;
    float nz = (len > 0.0f) ? (d.z / len) : 0.0f;
    return {
        origin.x + nx * k * radiusPx,
        origin.y - nz * k * radiusPx,        // invert y for screen-down
    };
}

void render(const data::MockGameFeed& feed,
            const esp::CameraState& cam,
            const core::RadarSettings& s,
            ImDrawList* target) noexcept {
    if (!s.enabled) return;

    // Caller may supply its own draw list (and clip rect); default is the
    // foreground list for a standalone overlay.
    ImDrawList* dl = target != nullptr ? target : ImGui::GetForegroundDrawList();
    if (dl == nullptr) return;

    // The shell owns the radar's palette: the settings still carry their own
    // colour slots, but the live look is oxblood and gold like everything else.
    const ui::Palette& p = ui::palette();
    const ImVec2 origin{ s.posPixels.x, s.posPixels.y };
    const ImU32 ring   = p.border;
    const ImU32 cross  = ui::withAlpha(p.border, 150);
    const ImU32 sweep  = ui::withAlpha(p.gold, 68);
    const ImU32 self   = p.gold;
    const ImU32 friendC = p.ok;
    const ImU32 enemyC  = p.err;

    dl->AddCircleFilled(origin, s.radiusPx, ui::rgba(16, 9, 12), 72);
    dl->AddCircleFilled(origin, s.radiusPx * .5f, ui::rgba(22, 11, 15), 64);
    dl->AddCircle(origin, s.radiusPx, ring, 72, 1.3f);
    dl->AddLine(ImVec2(origin.x - s.radiusPx, origin.y),
                ImVec2(origin.x + s.radiusPx, origin.y), cross, 1.0f);
    dl->AddLine(ImVec2(origin.x, origin.y - s.radiusPx),
                ImVec2(origin.x, origin.y + s.radiusPx), cross, 1.0f);

    // Camera indicator: a compact gold arrow at the centre pointing along the
    // camera yaw, plus cardinal ticks around the ring.
    const float angle = s.rotateWithCamera ? cam.yawRad : 0.0f;
    const float tipLen = s.radiusPx * 0.20f;
    const float tipW = s.radiusPx * 0.055f;
    const float dx = std::sin(-angle);
    const float dy = -std::cos(-angle);
    dl->AddTriangleFilled(
        ImVec2(origin.x + dx * tipLen, origin.y + dy * tipLen),
        ImVec2(origin.x - dy * tipW - dx * tipW * 0.5f,
               origin.y + dx * tipW - dy * tipW * 0.5f),
        ImVec2(origin.x + dy * tipW - dx * tipW * 0.5f,
               origin.y - dx * tipW - dy * tipW * 0.5f), sweep);

    for (int i = 0; i < 4; ++i) {
        const float a = i * 1.57079633f;
        const ImVec2 outer{ origin.x + std::cos(a) * s.radiusPx,
                            origin.y + std::sin(a) * s.radiusPx };
        const ImVec2 inner{ origin.x + std::cos(a) * (s.radiusPx - ui::sp(7.0f)),
                            origin.y + std::sin(a) * (s.radiusPx - ui::sp(7.0f)) };
        dl->AddLine(inner, outer, ui::withAlpha(p.textSoft, 120), 1.0f);
    }

    auto drawBlip = [&](Vec3 p3, ImU32 c, float r = 3.0f, float dirRad = 0.0f) {
        const Vec2 pos = worldToRadar(p3, cam.pos, cam.yawRad,
                                      Vec2{ origin.x, origin.y }, s.radiusPx,
                                      s.range, s.rotateWithCamera);
        const ImVec2 imguiPos{ pos.x, pos.y };
        dl->AddCircleFilled(imguiPos, r, c, 12);
        const float dx = std::cos(-dirRad) * (r + 6.0f);
        const float dy = std::sin(-dirRad) * (r + 6.0f);
        dl->AddLine(imguiPos, ImVec2(imguiPos.x + dx, imguiPos.y + dy),
                    ui::withAlpha(c, 180), 1.5f);
    };

    for (const auto& pl : feed.players()) {
        if (pl.isLocal) continue;
        drawBlip(pl.origin, pl.isFriend ? friendC : enemyC, 3.0f, pl.yawRad);
    }

    // Player pip last so it never disappears under a blip.
    dl->AddCircleFilled(origin, 3.2f, self, 12);
    dl->AddCircle(origin, s.radiusPx * .06f, ui::withAlpha(self, 170), 24, 1.0f);
}

} // namespace krk::features::radar
