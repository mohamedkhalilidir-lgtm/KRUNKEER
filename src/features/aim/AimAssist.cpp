#include "features/aim/AimAssist.h"
#include "ui/Theme.h"

#include <algorithm>
#include <cmath>

namespace krk::features::aim {

using core::Mat4;

std::optional<Target> pickTarget(const data::MockGameFeed& feed,
                                  const esp::CameraState& cam,
                                  const core::AimSettings& s,
                                  Vec2 cursor) noexcept {
    if (!s.enabled) return std::nullopt;

    Mat4 view = Mat4::rotationY(-cam.yawRad - core::kHalfPi) *
                Mat4::translation({ -cam.pos.x, -cam.pos.y, -cam.pos.z });
    Mat4 proj = Mat4::perspective(cam.fovYRadians, cam.aspect, cam.zn, cam.zf);

    std::optional<Target> best;
    const float fovR = s.fovPixels;
    for (const auto& p : feed.players()) {
        if (p.isLocal) continue;
        Vec3 bp;
        switch (s.targetBone) {
        case 1: bp = { p.origin.x, p.origin.y + 1.4f, p.origin.z }; break;
        case 2: bp = { p.origin.x, p.origin.y - 1.0f, p.origin.z }; break;
        default: bp = { p.origin.x, p.origin.y + 1.7f, p.origin.z }; break;
        }
        auto pp = core::projectWorld(view, proj, bp, feed.viewport());
        if (!pp.inFront) continue;
        Vec2 d{ pp.screen.x - cursor.x, pp.screen.y - cursor.y };
        float distPx = std::sqrt(d.x * d.x + d.y * d.y);
        if (distPx > fovR) continue;

        // Score: closer center + closer in world.
        float score = -(distPx / std::max(1.0f, fovR)) - pp.depth * 1e-3f;
        if (!best || score > best->score) {
            best = Target{ pp.screen, pp.depth, p.id, score };
        }
    }
    return best;
}

Vec2 smoothed(Vec2 current, Vec2 target, float smoothing, float dt) noexcept {
    if (smoothing <= 0.0f) return target;
    // smoothing acts like a time constant: alpha = clamp(dt/(smoothing*dt), …)
    // dt cancels out cleanly when dt > 0; clamp alpha in (0,1].
    float alpha = 1.0f - std::exp(-dt * std::max(0.01f, smoothing));
    alpha = std::clamp(alpha, 0.0f, 1.0f);
    return { current.x + (target.x - current.x) * alpha,
             current.y + (target.y - current.y) * alpha };
}

void renderFovCircle(const core::AimSettings& s, Vec2 cursor, ImDrawList* target) noexcept {
    ImDrawList* dl = target != nullptr ? target : ImGui::GetForegroundDrawList();
    if (dl == nullptr) return;
    if (!s.showFovCircle) return;

    ImVec4 c = ui::ToIm(s.fovColor);
    dl->AddCircle(ImVec2(cursor.x, cursor.y), s.fovPixels,
                  IM_COL32(c.x*255, c.y*255, c.z*255, c.w*255), 64, 1.5f);
}

void renderAimTrace(const std::optional<Target>& t, Vec2 cursor, Vec2 smoothedPoint,
                    ImDrawList* target) noexcept {
    ImDrawList* dl = target != nullptr ? target : ImGui::GetForegroundDrawList();
    if (dl == nullptr || !t.has_value()) return;

    const ui::Palette& p = ui::palette();
    ImVec2 cur{ cursor.x, cursor.y };
    ImVec2 sm { smoothedPoint.x, smoothedPoint.y };
    ImVec2 tg { t->screenPos.x, t->screenPos.y };
    dl->AddLine(cur, sm, IM_COL32(243, 236, 228, 120), 1.0f);
    dl->AddLine(sm, tg, IM_COL32(214, 154, 62, 190), 1.4f);
    dl->AddCircleFilled(tg, 4.0f, p.err);
    dl->AddCircleFilled(cur, 2.5f, p.text);
}

} // namespace krk::features::aim
