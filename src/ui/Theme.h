#pragma once
//
// ui/Theme.h
//
// ImGui theme + a small set of dark-mode palette helpers shared by
// every feature panel.
//

#include "core/Config.h"
#include <imgui.h>

namespace krk::ui {

void applyDark(const core::Color4& bg) noexcept;
ImVec4 ToIm(const core::Color4& c) noexcept;

// Helper: dim/lerp.
ImVec4 mix(ImVec4 a, ImVec4 b, float t) noexcept;

} // namespace krk::ui
