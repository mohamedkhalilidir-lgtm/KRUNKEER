#include "features/esp/EspRenderer.h"
#include "ui/Theme.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstring>

namespace krk::features::esp {

using core::Mat4;

namespace {

ImU32 clampCol(ImVec4 c) noexcept {
    auto sat = [](float v) {
        if (v < 0.0f) return 0;
        if (v > 1.0f) return 255;
        return static_cast<int>(v * 255.0f);
    };
    return IM_COL32(sat(c.x), sat(c.y), sat(c.z), sat(c.w));
}

} // namespace

EspFrame build(const data::MockGameFeed& feed,
               const CameraState& cam,
               const core::EspSettings& s,
               Vec2 viewport) {
    EspFrame out{};
    if (!s.enabled) return out;

    Mat4 view = Mat4::rotationY(-cam.yawRad - core::kHalfPi) *
                Mat4::translation({ -cam.pos.x, -cam.pos.y, -cam.pos.z });
    Mat4 proj = Mat4::perspective(cam.fovYRadians, cam.aspect, cam.zn, cam.zf);

    const auto& players = feed.players();
    out.visible.reserve(players.size());
    for (const auto& p : players) {
        if (p.isLocal) continue;
        float d = p.distanceFromLocal;
        if (d > s.maxDistance) continue;

        // Project feet and head; if either lands behind, this player is occluded.
        Vec3 feet = { p.origin.x, p.origin.y - 1.0f, p.origin.z };
        Vec3 head = { p.origin.x, p.origin.y + 1.7f, p.origin.z };
        auto pf = core::projectWorld(view, proj, feet, viewport);
        auto ph = core::projectWorld(view, proj, head, viewport);
        if (!pf.inFront || !ph.inFront) continue;
        if (ph.screen.y >= pf.screen.y) continue;

        const Vec3 cameraRight{ -std::sin(cam.yawRad), 0.0f, std::cos(cam.yawRad) };
        const Vec3 headLeft = head - cameraRight * 0.35f;
        const Vec3 headRight = head + cameraRight * 0.35f;
        const auto pl = core::projectWorld(view, proj, headLeft, viewport);
        const auto pr = core::projectWorld(view, proj, headRight, viewport);
        if (!pl.inFront || !pr.inFront) continue;

        EspFrame::Item it{};
        it.id       = p.id;
        it.distance = d;
        it.health01 = p.health01;
        it.name     = p.name;
        it.head     = head;
        it.feet     = feet;

        // Project bone positions for skeleton.
        for (std::size_t b = 0; b < p.bones.size() && b < it.bones.size(); ++b) {
            Vec3 bp{ p.origin.x + p.bones[b].pos.x,
                     p.origin.y + p.bones[b].pos.y,
                     p.origin.z + p.bones[b].pos.z };
            auto pp = core::projectWorld(view, proj, bp, viewport);
            it.bones[b].screen = pp.screen;
            it.bones[b].visible = pp.inFront;
        }

        it.layout.topLeft   = { std::min(pl.screen.x, pr.screen.x), ph.screen.y };
        it.layout.botRight  = { std::max(pl.screen.x, pr.screen.x), pf.screen.y };
        it.layout.valid     = true;
        out.visible.push_back(it);
    }
    return out;
}

void render(const EspFrame& frame, const core::EspSettings& s, ImDrawList* target) noexcept {
    ImDrawList* dl = target != nullptr ? target : ImGui::GetForegroundDrawList();
    if (dl == nullptr) return;

    // Skeleton link order: head→chest→pelvis + arms/feet.
    static constexpr std::size_t kLinks[][2] = {
        {0,1}, {1,2}, {1,3}, {1,4}, {2,5}, {3,5}, {4,5}
    };

    for (const auto& it : frame.visible) {
        if (!it.layout.valid) continue;
        const float left   = it.layout.topLeft.x;
        const float top    = it.layout.topLeft.y;
        const float right  = it.layout.botRight.x;
        const float bottom = it.layout.botRight.y;
        const float w = right - left;
        const float h = bottom - top;

        if (s.box) {
            ImVec4 c = ui::ToIm(s.boxColor);
            dl->AddRect(ImVec2(left, top), ImVec2(right, bottom),
                        clampCol(c), 0.0f, 0, 1.4f);
            dl->AddRectFilled(ImVec2(left, top), ImVec2(right, top + h*0.08f),
                              IM_COL32(0, 0, 0, 90));
        }

        if (s.skeleton) {
            ImVec4 bc = ui::ToIm(s.boneColor);
            for (auto& ln : kLinks) {
                if (ln[0] >= it.bones.size() || ln[1] >= it.bones.size()) continue;
                const auto& a = it.bones[ln[0]];
                const auto& b = it.bones[ln[1]];
                if (!a.visible || !b.visible) continue;
                dl->AddLine(ImVec2(a.screen.x, a.screen.y),
                            ImVec2(b.screen.x, b.screen.y),
                            clampCol(bc), 1.6f);
            }
        }

        if (s.healthBar) {
            float fill = std::clamp(it.health01, 0.0f, 1.0f);
            ImVec4 hc = ui::ToIm(s.healthColor);
            float bw = 3.0f;
            float fx = right + 4.0f;
            dl->AddRectFilled(ImVec2(fx, top), ImVec2(fx + bw, bottom),
                              IM_COL32(0, 0, 0, 140), 1.0f);
            float fy = top + (1.0f - fill) * h;
            dl->AddRectFilled(ImVec2(fx, fy), ImVec2(fx + bw, bottom),
                              clampCol(hc), 1.0f);
        }

        if (s.names || s.showDist) {
            char buf[64];
            buf[0] = '\0';
            if (s.names)   std::snprintf(buf, sizeof(buf), "%s", it.name.c_str());
            std::size_t len = std::strlen(buf);
            if (s.showDist) std::snprintf(buf + len, sizeof(buf) - len, "  %.0fm", it.distance);
            ImVec4 c = s.names ? ui::ToIm(s.nameColor) : ui::ToIm(s.distColor);
            ImVec2 ts = ImGui::CalcTextSize(buf);
            ImVec2 pos{ left + (w - ts.x) * 0.5f, top - ts.y - 4.0f };
            dl->AddText(pos, clampCol(c), buf);
        }
    }
}

} // namespace krk::features::esp
