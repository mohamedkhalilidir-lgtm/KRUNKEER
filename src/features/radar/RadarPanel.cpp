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

    ImVec4 bg     = ui::ToIm(s.bgColor);
    ImVec4 border = ui::ToIm(s.borderColor);
    ImVec2 origin { s.posPixels.x, s.posPixels.y };
    dl->AddCircleFilled(origin, s.radiusPx,
                        IM_COL32(bg.x*255, bg.y*255, bg.z*255, bg.w*255), 64);
    dl->AddCircle(origin, s.radiusPx,
                  IM_COL32(border.x*255, border.y*255, border.z*255, border.w*255), 64, 1.4f);
    dl->AddLine(ImVec2(origin.x - s.radiusPx, origin.y),
                ImVec2(origin.x + s.radiusPx, origin.y),
                IM_COL32(border.x*255, border.y*255, border.z*255, int(border.w*120)), 1.0f);
    dl->AddLine(ImVec2(origin.x, origin.y - s.radiusPx),
                ImVec2(origin.x, origin.y + s.radiusPx),
                IM_COL32(border.x*255, border.y*255, border.z*255, int(border.w*120)), 1.0f);

    // Camera indicator.
    ImVec4 self = ui::ToIm(s.selfColor);
    float angle = s.rotateWithCamera ? cam.yawRad : 0.0f;
    float ax = std::sin(-angle) * (s.radiusPx * 0.35f);
    float ay = -std::cos(-angle) * (s.radiusPx * 0.35f);
    dl->AddTriangleFilled(
        ImVec2(origin.x + ax,         origin.y + ay),
        ImVec2(origin.x - ax + ay*0.4f, origin.y - ay - ax*0.4f),
        ImVec2(origin.x - ax - ay*0.4f, origin.y - ay + ax*0.4f),
        IM_COL32(self.x*255, self.y*255, self.z*255, self.w*255));

    auto drawBlip = [&](Vec3 p, const core::Color4& c, float r = 3.0f, float dirRad = 0.0f) {
        ImVec4 cv = ui::ToIm(c);
        const Vec2 pos = worldToRadar(p, cam.pos, cam.yawRad,
                                      Vec2{ origin.x, origin.y }, s.radiusPx,
                                      s.range, s.rotateWithCamera);
        const ImVec2 imguiPos{ pos.x, pos.y };
        dl->AddCircleFilled(imguiPos, r,
            IM_COL32(cv.x*255, cv.y*255, cv.z*255, cv.w*255));
        float dx = std::cos(-dirRad) * (r + 6.0f);
        float dy = std::sin(-dirRad) * (r + 6.0f);
        dl->AddLine(imguiPos, ImVec2(imguiPos.x + dx, imguiPos.y + dy),
            IM_COL32(cv.x*255, cv.y*255, cv.z*255, int(cv.w*180)), 1.5f);
    };

    for (const auto& p : feed.players()) {
        if (p.isLocal) continue;
        const core::Color4& col = p.isFriend ? s.friendColor : s.enemyColor;
        drawBlip(p.origin, col, 3.0f, p.yawRad);
    }
}

} // namespace krk::features::radar
