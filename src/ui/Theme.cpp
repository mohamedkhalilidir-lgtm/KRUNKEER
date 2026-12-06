#include "ui/Theme.h"

namespace krk::ui {

ImVec4 ToIm(const core::Color4& c) noexcept {
    return ImVec4(c.r, c.g, c.b, c.a);
}

ImVec4 mix(ImVec4 a, ImVec4 b, float t) noexcept {
    return ImVec4(a.x + (b.x - a.x) * t,
                  a.y + (b.y - a.y) * t,
                  a.z + (b.z - a.z) * t,
                  a.w + (b.w - a.w) * t);
}

void applyDark(const core::Color4& bg) noexcept {
    ImGuiStyle& s = ImGui::GetStyle();
    ImVec4* c = s.Colors;
    ImVec4 bgCol = ToIm(bg);

    c[ImGuiCol_WindowBg]        = bgCol;
    c[ImGuiCol_ChildBg]         = ImVec4(0.071f, 0.082f, 0.106f, 1.0f);
    c[ImGuiCol_PopupBg]         = ImVec4(0.094f, 0.110f, 0.141f, 1.0f);
    c[ImGuiCol_Border]          = ImVec4(0.20f, 0.22f, 0.27f, 0.50f);
    c[ImGuiCol_FrameBg]         = ImVec4(0.094f, 0.106f, 0.133f, 1.0f);
    c[ImGuiCol_FrameBgHovered]  = ImVec4(0.12f, 0.14f, 0.18f, 1.00f);
    c[ImGuiCol_FrameBgActive]   = ImVec4(0.16f, 0.19f, 0.24f, 1.00f);
    c[ImGuiCol_TitleBg]         = ImVec4(0.035f, 0.039f, 0.051f, 1.00f);
    c[ImGuiCol_TitleBgActive]   = ImVec4(0.071f, 0.082f, 0.106f, 1.00f);
    c[ImGuiCol_MenuBarBg]       = ImVec4(0.10f, 0.12f, 0.15f, 1.00f);
    c[ImGuiCol_CheckMark]       = ImVec4(0.94f, 0.39f, 0.21f, 1.0f);
    c[ImGuiCol_SliderGrab]      = ImVec4(0.94f, 0.39f, 0.21f, 1.0f);
    c[ImGuiCol_SliderGrabActive]= ImVec4(1.0f, 0.50f, 0.30f, 1.0f);
    c[ImGuiCol_Button]          = ImVec4(0.094f, 0.110f, 0.141f, 1.00f);
    c[ImGuiCol_ButtonHovered]   = ImVec4(0.94f, 0.39f, 0.21f, 0.85f);
    c[ImGuiCol_ButtonActive]    = ImVec4(1.0f, 0.50f, 0.30f, 1.00f);
    c[ImGuiCol_Text]            = ImVec4(0.95f, 0.96f, 0.98f, 1.00f);
    c[ImGuiCol_TextDisabled]    = ImVec4(0.50f, 0.55f, 0.60f, 1.00f);

    s.WindowRounding    = 10.0f;
    s.FrameRounding     = 4.0f;
    s.GrabRounding      = 4.0f;
    s.WindowBorderSize  = 1.0f;
    s.FrameBorderSize   = 1.0f;
    s.ScrollbarSize     = 12.0f;
    s.WindowPadding = ImVec2(18, 16);
    s.ItemSpacing = ImVec2(10, 9);
    s.ChildRounding = 8.0f;
    s.FramePadding = ImVec2(10, 7);
}

} // namespace krk::ui
