#include "ui/Theme.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>

namespace krk::ui {

// ---------------------------------------------------------------------------
// Palette
// ---------------------------------------------------------------------------
// Sampled from the loader's KRUNKER mark: oxblood ground, warm ink, gold.
// Nothing here is blue. That is the whole point of the ramp.
const Palette& palette() noexcept {
    static const Palette p = {
        /*bgTop    */ IM_COL32(18, 8, 12, 255),
        /*bgBot    */ IM_COL32(8, 4, 6, 255),
        /*card     */ IM_COL32(24, 12, 16, 255),
        /*cardHi   */ IM_COL32(31, 16, 21, 255),
        /*logBg    */ IM_COL32(27, 14, 18, 255),
        /*border   */ IM_COL32(48, 27, 33, 255),
        /*borderHi */ IM_COL32(74, 44, 52, 255),
        /*text     */ IM_COL32(243, 236, 228, 255),
        /*textSoft */ IM_COL32(198, 178, 170, 255),
        /*dim      */ IM_COL32(146, 116, 116, 255),
        /*gold     */ IM_COL32(214, 154, 62, 255),
        /*goldHi   */ IM_COL32(245, 214, 141, 255),
        /*goldDeep */ IM_COL32(148, 100, 34, 255),
        /*accentA  */ IM_COL32(198, 141, 47, 255),
        /*accentB  */ IM_COL32(243, 209, 137, 255),
        /*ok       */ IM_COL32(74, 200, 152, 255),
        /*err      */ IM_COL32(255, 106, 96, 255),
        /*ink      */ IM_COL32(26, 12, 8, 255),
    };
    return p;
}

ImU32 rgba(int r, int g, int b, int a) noexcept {
    return IM_COL32(r, g, b, a);
}

ImU32 withAlpha(ImU32 c, int a) noexcept {
    return (c & 0x00FFFFFFu) | (static_cast<ImU32>(a & 0xFF) << 24);
}

ImVec4 ToIm(const core::Color4& c) noexcept {
    return ImVec4(c.r, c.g, c.b, c.a);
}

ImVec4 mix(ImVec4 a, ImVec4 b, float t) noexcept {
    return ImVec4(a.x + (b.x - a.x) * t,
                  a.y + (b.y - a.y) * t,
                  a.z + (b.z - a.z) * t,
                  a.w + (b.w - a.w) * t);
}

namespace {

// Screen-space scale, set by applyDark(). Font sizes handed to DrawList calls
// are final pixels, so every literal step in the ramp goes through px().
float g_scale = 1.0f;

inline float px(float v) noexcept { return v * g_scale; }

inline ImU32 alpha(ImU32 c, int a) noexcept { return withAlpha(c, a); }

inline bool fileExists(const std::string& path) noexcept {
    std::ifstream f(path, std::ios::binary);
    return f.good();
}

} // namespace

// ---------------------------------------------------------------------------
// Type
// ---------------------------------------------------------------------------
Fonts& fonts() noexcept {
    static Fonts f;
    return f;
}

ImFont* bodyFont() noexcept { Fonts& f = fonts(); return f.body ? f.body : ImGui::GetFont(); }
ImFont* semiFont() noexcept { Fonts& f = fonts(); return f.semibold ? f.semibold : ImGui::GetFont(); }
ImFont* monoFont() noexcept { Fonts& f = fonts(); return f.mono ? f.mono : ImGui::GetFont(); }

void loadFonts() noexcept {
    ImGuiIO& io = ImGui::GetIO();
    Fonts& f = fonts();

    std::string dir = "C:\\Windows\\Fonts\\";
    if (const char* windir = std::getenv("WINDIR")) {
        dir = std::string(windir) + "\\Fonts\\";
    }

    struct Spec {
        const char* file;
        float       size;
        ImFont**    slot;
    };
    // One face per role, not one size per role: 1.92 rasterises on demand,
    // so PushFont() can ask for 10 px or 24 px from the same file.
    const Spec specs[] = {
        { "segoeui.ttf",  15.0f, &f.body     },
        { "seguisb.ttf",  15.0f, &f.semibold },
        { "georgiab.ttf", 34.0f, &f.serif    },
        { "consola.ttf",  14.0f, &f.mono     },
    };

    for (const Spec& s : specs) {
        const std::string path = dir + s.file;
        if (!fileExists(path)) continue;
        if (ImFont* loaded = io.Fonts->AddFontFromFileTTF(path.c_str(), s.size)) {
            *s.slot = loaded;
        }
    }

    if (!f.body) f.body = io.Fonts->AddFontDefault();
    if (!f.semibold) f.semibold = f.body;
    if (!f.serif) f.serif = f.body;
    if (!f.mono) f.mono = f.body;
    io.FontDefault = f.body;
}

// ---------------------------------------------------------------------------
// Style
// ---------------------------------------------------------------------------
void applyDark(const core::Color4& bg, float scale) noexcept {
    ImGuiStyle& s = ImGui::GetStyle();
    ImVec4* c = s.Colors;
    const Palette& p = palette();

    g_scale = (scale > 0.01f) ? scale : 1.0f;

    auto put = [c](ImGuiCol idx, ImU32 col) {
        ImVec4 v = ImGui::ColorConvertU32ToFloat4(col);
        c[idx] = v;
    };

    put(ImGuiCol_Text,                  p.text);
    put(ImGuiCol_TextDisabled,          p.dim);
    put(ImGuiCol_WindowBg,              rgba(static_cast<int>(bg.r * 255.0f),
                                             static_cast<int>(bg.g * 255.0f),
                                             static_cast<int>(bg.b * 255.0f),
                                             static_cast<int>(bg.a * 255.0f)));
    put(ImGuiCol_ChildBg,               p.logBg);
    put(ImGuiCol_PopupBg,               p.card);
    put(ImGuiCol_Border,                p.border);
    put(ImGuiCol_BorderShadow,          IM_COL32(0, 0, 0, 0));

    put(ImGuiCol_FrameBg,               p.card);
    put(ImGuiCol_FrameBgHovered,        p.cardHi);
    put(ImGuiCol_FrameBgActive,         p.cardHi);
    put(ImGuiCol_CheckboxSelectedBg,    p.cardHi);
    put(ImGuiCol_CheckMark,             p.gold);
    put(ImGuiCol_InputTextCursor,       p.goldHi);

    put(ImGuiCol_SliderGrab,            p.gold);
    put(ImGuiCol_SliderGrabActive,      p.goldHi);

    put(ImGuiCol_Button,                p.card);
    put(ImGuiCol_ButtonHovered,         p.cardHi);
    put(ImGuiCol_ButtonActive,          p.cardHi);

    put(ImGuiCol_Header,                p.cardHi);
    put(ImGuiCol_HeaderHovered,         p.cardHi);
    put(ImGuiCol_HeaderActive,          p.cardHi);

    put(ImGuiCol_Separator,             p.border);
    put(ImGuiCol_SeparatorHovered,      p.borderHi);
    put(ImGuiCol_SeparatorActive,       p.borderHi);

    put(ImGuiCol_TitleBg,               p.bgBot);
    put(ImGuiCol_TitleBgActive,         p.bgTop);
    put(ImGuiCol_TitleBgCollapsed,      p.bgBot);
    put(ImGuiCol_MenuBarBg,             p.card);

    put(ImGuiCol_ScrollbarBg,           IM_COL32(0, 0, 0, 0));
    put(ImGuiCol_ScrollbarGrab,         p.border);
    put(ImGuiCol_ScrollbarGrabHovered,  p.borderHi);
    put(ImGuiCol_ScrollbarGrabActive,   p.goldDeep);

    put(ImGuiCol_ResizeGrip,            IM_COL32(0, 0, 0, 0));
    put(ImGuiCol_ResizeGripHovered,     p.borderHi);
    put(ImGuiCol_ResizeGripActive,      p.gold);

    put(ImGuiCol_Tab,                   p.card);
    put(ImGuiCol_TabHovered,            p.cardHi);
    put(ImGuiCol_TabSelected,           p.cardHi);
    put(ImGuiCol_TabSelectedOverline,   p.gold);
    put(ImGuiCol_TabDimmed,             p.card);
    put(ImGuiCol_TabDimmedSelected,     p.cardHi);
    put(ImGuiCol_TabDimmedSelectedOverline, p.goldDeep);

    put(ImGuiCol_PlotLines,             p.textSoft);
    put(ImGuiCol_PlotLinesHovered,      p.goldHi);
    put(ImGuiCol_PlotHistogram,         p.accentA);
    put(ImGuiCol_PlotHistogramHovered,  p.goldHi);

    put(ImGuiCol_TableHeaderBg,         p.cardHi);
    put(ImGuiCol_TableBorderStrong,     p.border);
    put(ImGuiCol_TableBorderLight,      p.border);
    put(ImGuiCol_TableRowBg,            IM_COL32(0, 0, 0, 0));
    put(ImGuiCol_TableRowBgAlt,         IM_COL32(255, 255, 255, 6));

    put(ImGuiCol_TextLink,              p.gold);
    put(ImGuiCol_TextSelectedBg,        alpha(p.gold, 51));
    put(ImGuiCol_DragDropTarget,        p.gold);
    put(ImGuiCol_NavCursor,             p.gold);
    put(ImGuiCol_NavWindowingHighlight, p.goldHi);
    put(ImGuiCol_NavWindowingDimBg,     rgba(8, 4, 6, 178));
    put(ImGuiCol_ModalWindowDimBg,      rgba(8, 4, 6, 178));

    // Type scaling: stock widgets (Checkbox, Slider, InputText) read these,
    // our own primitives pass final pixel sizes to the draw list.
    s.FontScaleMain = g_scale;

    s.WindowRounding     = px(13.0f);
    s.ChildRounding      = px(11.0f);
    s.FrameRounding      = px(7.0f);
    s.GrabRounding       = px(7.0f);
    s.PopupRounding      = px(10.0f);
    s.ScrollbarRounding  = px(7.0f);
    s.TabRounding        = px(7.0f);
    s.WindowBorderSize   = 1.0f;
    s.ChildBorderSize    = 1.0f;
    s.FrameBorderSize    = 0.0f;
    s.PopupBorderSize    = 1.0f;
    s.ScrollbarSize      = px(10.0f);
    s.WindowPadding      = ImVec2(px(16.0f), px(14.0f));
    s.FramePadding       = ImVec2(px(10.0f), px(6.0f));
    s.CellPadding        = ImVec2(px(8.0f), px(4.0f));
    s.ItemSpacing        = ImVec2(px(10.0f), px(9.0f));
    s.ItemInnerSpacing   = ImVec2(px(8.0f), px(6.0f));
    s.IndentSpacing      = px(16.0f);
    s.ColumnsMinSpacing  = px(8.0f);
    s.ScrollbarPadding   = px(4.0f);
    s.ButtonTextAlign    = ImVec2(0.5f, 0.5f);
    s.SelectableTextAlign = ImVec2(0.0f, 0.5f);
}

float sidebarWidth(float displayWidth) noexcept {
    return std::clamp(displayWidth * 0.19f, 210.0f, 260.0f);
}

float cardHeaderHeight() noexcept {
    return px(30.0f);
}

float scale() noexcept {
    return g_scale;
}

float sp(float v) noexcept {
    return px(v);
}

// ---------------------------------------------------------------------------
// Primitives
// ---------------------------------------------------------------------------
void mark(ImDrawList* dl, const ImVec2& tl, float size) noexcept {
    if (!dl || size <= 1.0f) return;

    const ImVec2 br{ tl.x + size, tl.y + size };
    const float radius = size * 0.30f;

    dl->AddRectFilled(tl, br, rgba(46, 12, 19), radius);
    dl->AddRect(tl, br, rgba(84, 58, 28, 190), radius, 0, std::max(1.0f, size * 0.022f));

    ImFont* f = fonts().serif ? fonts().serif : ImGui::GetFont();
    if (!f) return;

    const float kSize = size * 0.86f;
    const ImVec2 ks = f->CalcTextSizeA(kSize, FLT_MAX, 0.0f, "K");
    const ImVec2 kp{ tl.x + (size - ks.x) * 0.5f, tl.y + (size - ks.y) * 0.5f - size * 0.02f };

    // Offset shadow first: the loader fakes a serif edge with eight copies.
    const float e = std::max(1.0f, size * 0.02f);
    const ImU32 shade = rgba(22, 5, 9, 170);
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0) continue;
            dl->AddText(f, kSize, ImVec2(kp.x + dx * e, kp.y + dy * e), shade, "K");
        }
    }
    dl->AddText(f, kSize, kp, rgba(233, 190, 112), "K");

    // The sweep: an ellipse arc tilted across the base of the letter.
    constexpr int kSegments = 40;
    const float cx = tl.x + size * 0.50f;
    const float cy = tl.y + size * 0.63f;
    const float rx = size * 0.53f;
    const float ry = size * 0.17f;
    const float tilt = -13.0f * 3.14159265358979f / 180.0f;
    const float ct = std::cos(tilt), st = std::sin(tilt);

    ImVec2 pts[kSegments + 1];
    for (int i = 0; i <= kSegments; ++i) {
        const float a = (6.0f + 205.0f * (static_cast<float>(i) / kSegments)) * 3.14159265358979f / 180.0f;
        const float x = std::cos(a) * rx;
        const float y = std::sin(a) * ry;
        pts[i] = ImVec2(cx + x * ct - y * st, cy + x * st + y * ct);
    }
    dl->AddPolyline(pts, kSegments + 1, rgba(245, 214, 141, 238), 0,
                    std::max(1.0f, size * 0.045f));
}

float trackedWidth(ImFont* f, float size, const char* text, float track) noexcept {
    if (!f || !text || !*text) return 0.0f;

    float w = 0.0f;
    int n = 0;
    for (const char* p = text; *p; ++p, ++n) {
        const char ch = *p;
        w += f->CalcTextSizeA(size, FLT_MAX, 0.0f, &ch, &ch + 1).x;
    }
    return w + track * static_cast<float>(std::max(0, n - 1));
}

void trackedText(ImDrawList* dl, ImFont* f, float size, const ImVec2& pos,
                 ImU32 col, const char* text, float track) noexcept {
    if (!dl || !f || !text) return;

    ImVec2 at = pos;
    for (const char* p = text; *p; ++p) {
        const char ch = *p;
        dl->AddText(f, size, at, col, &ch, &ch + 1);
        at.x += f->CalcTextSizeA(size, FLT_MAX, 0.0f, &ch, &ch + 1).x + track;
    }
}

void sectionLabel(const char* text, float track) {
    ImFont* f = fonts().semibold ? fonts().semibold : ImGui::GetFont();
    const float size = px(10.0f);
    const float t = px(track);
    const float w = trackedWidth(f, size, text, t);

    const ImVec2 pos = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(w, size + px(3.0f)));
    trackedText(ImGui::GetWindowDrawList(), f, size, pos, palette().dim, text, t);
}

void chip(const char* text) {
    const ImVec2 box{ chipWidth(text), chipHeight() };
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    ImGui::Dummy(box);

    ImFont* f = fonts().semibold ? fonts().semibold : ImGui::GetFont();
    const float size = px(9.5f);
    const float t = px(0.8f);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 br{ pos.x + box.x, pos.y + box.y };
    dl->AddRectFilled(pos, br, alpha(palette().gold, 22), px(6.0f));
    dl->AddRect(pos, br, alpha(palette().gold, 70), px(6.0f));
    trackedText(dl, f, size, ImVec2(pos.x + px(7.0f), pos.y + px(4.0f)),
                palette().gold, text, t);
}

float chipWidth(const char* text) noexcept {
    ImFont* f = fonts().semibold ? fonts().semibold : ImGui::GetFont();
    return trackedWidth(f, px(9.5f), text, px(0.8f)) + px(14.0f);
}

float chipHeight() noexcept {
    return px(9.5f) + px(8.0f);
}

void pill(const char* text, bool on) {
    const float h = px(28.0f);
    const ImVec2 box{ pillWidth(text), h };

    const ImVec2 pos = ImGui::GetCursorScreenPos();
    ImGui::Dummy(box);

    ImFont* f = fonts().semibold ? fonts().semibold : ImGui::GetFont();
    const float size = px(10.0f);
    const float t = px(1.2f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 br{ pos.x + box.x, pos.y + box.y };
    const Palette& p = palette();

    dl->AddRectFilled(pos, br, on ? rgba(18, 40, 32) : p.card, h * 0.5f);
    dl->AddRect(pos, br, on ? rgba(52, 96, 80) : p.border, h * 0.5f);

    const ImVec2 dot{ pos.x + px(15.0f), pos.y + h * 0.5f };
    dl->AddCircleFilled(dot, px(3.2f), on ? p.ok : rgba(112, 86, 86));
    if (on) dl->AddCircle(dot, px(5.4f), alpha(p.ok, 90), 0, 1.0f);

    trackedText(dl, f, size,
                ImVec2(pos.x + px(26.0f), pos.y + (h - size) * 0.5f - px(0.5f)),
                on ? p.ok : p.dim, text, t);
}

float pillWidth(const char* text) noexcept {
    ImFont* f = fonts().semibold ? fonts().semibold : ImGui::GetFont();
    return trackedWidth(f, px(10.0f), text, px(1.2f)) + px(42.0f);
}

bool primaryButton(const char* label, const ImVec2& size) {
    ImGui::PushID(label);
    const bool pressed = ImGui::InvisibleButton("##hit", size);
    const bool hovered = ImGui::IsItemHovered();
    const bool held = ImGui::IsItemActive();
    ImGui::PopID();

    const ImVec2 pos = ImGui::GetItemRectMin();
    const ImVec2 br{ pos.x + size.x, pos.y + size.y };
    const float r = px(9.0f);
    const Palette& p = palette();

    ImDrawList* dl = ImGui::GetWindowDrawList();

    // Stepped lift shadow, same trick as the loader: GDI/ImGui has no blur.
    for (int i = 3; i >= 1; --i) {
        const ImVec2 a{ pos.x - px(2.0f * i), pos.y + px(2.0f) };
        const ImVec2 b{ br.x + px(2.0f * i), br.y + px(1.0f) };
        dl->AddRectFilled(a, b, alpha(p.accentA, 10), r + px(2.0f * i));
    }

    const ImU32 top = held ? p.accentB : p.accentA;
    dl->AddRectFilled(pos, br, top, r);
    // Upper band: reads as a sheen without a second rounded shape underneath.
    dl->AddRectFilled(pos, ImVec2(br.x, pos.y + size.y * 0.52f), alpha(p.goldHi, 46), r);
    if (hovered) dl->AddRectFilled(pos, br, alpha(p.goldHi, 26), r);
    dl->AddRect(pos, br, alpha(p.goldHi, held ? 120 : 70), r);

    ImFont* f = fonts().semibold ? fonts().semibold : ImGui::GetFont();
    const float fs = px(13.5f);
    const ImVec2 ts = f->CalcTextSizeA(fs, FLT_MAX, 0.0f, label);
    dl->AddText(f, fs,
                ImVec2(pos.x + (size.x - ts.x) * 0.5f, pos.y + (size.y - ts.y) * 0.5f),
                p.ink, label);

    return pressed;
}

bool ghostButton(const char* label, const ImVec2& size) {
    ImGui::PushID(label);
    const bool pressed = ImGui::InvisibleButton("##hit", size);
    const bool hovered = ImGui::IsItemHovered();
    const bool held = ImGui::IsItemActive();
    ImGui::PopID();

    const ImVec2 pos = ImGui::GetItemRectMin();
    const ImVec2 br{ pos.x + size.x, pos.y + size.y };
    const float r = px(9.0f);
    const Palette& p = palette();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(pos, br, held || hovered ? p.cardHi : p.card, r);
    dl->AddRect(pos, br, hovered || held ? p.borderHi : p.border, r);

    ImFont* f = fonts().semibold ? fonts().semibold : ImGui::GetFont();
    const float fs = px(13.0f);
    const ImVec2 ts = f->CalcTextSizeA(fs, FLT_MAX, 0.0f, label);
    dl->AddText(f, fs,
                ImVec2(pos.x + (size.x - ts.x) * 0.5f, pos.y + (size.y - ts.y) * 0.5f),
                hovered ? p.text : p.textSoft, label);

    return pressed;
}

bool check(const char* label, bool* value) {
    ImGui::PushFont(bodyFont(), px(13.0f));
    const bool changed = ImGui::Checkbox(label, value);
    ImGui::PopFont();
    return changed;
}

bool navItem(const char* label, bool selected, const char* index) {
    const float h = px(36.0f);
    ImGui::PushID(label);
    const bool pressed = ImGui::InvisibleButton("##nav", ImVec2(ImGui::GetContentRegionAvail().x, h));
    const bool hovered = ImGui::IsItemHovered();
    ImGui::PopID();

    const ImVec2 pos = ImGui::GetItemRectMin();
    const ImVec2 br{ pos.x + ImGui::GetItemRectSize().x, pos.y + h };
    const float r = px(7.0f);
    const Palette& p = palette();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (selected) {
        dl->AddRectFilled(pos, br, alpha(p.gold, 20), r);
        dl->AddRectFilled(ImVec2(pos.x + px(1.0f), pos.y + px(8.0f)),
                          ImVec2(pos.x + px(4.0f), pos.y + h - px(8.0f)), p.gold, px(1.5f));
    } else if (hovered) {
        dl->AddRectFilled(pos, br, p.cardHi, r);
    }

    ImFont* f = fonts().semibold ? fonts().semibold : ImGui::GetFont();
    const float fs = px(13.0f);
    const ImVec2 ts = f->CalcTextSizeA(fs, FLT_MAX, 0.0f, label);
    dl->AddText(f, fs,
                ImVec2(pos.x + px(14.0f), pos.y + (h - ts.y) * 0.5f),
                selected ? p.goldHi : (hovered ? p.text : p.textSoft), label);

    if (index && *index) {
        ImFont* m = monoFont();
        const float ms = px(9.5f);
        const float t = px(1.0f);
        const float iw = trackedWidth(m, ms, index, t);
        trackedText(dl, m, ms,
                    ImVec2(br.x - px(12.0f) - iw, pos.y + (h - ms) * 0.5f),
                    selected ? alpha(p.gold, 210) : alpha(p.dim, 120), index, t);
    }

    return pressed;
}

void beginSurface(const char* id, const ImVec2& size, float rounding) {
    const Palette& p = palette();

    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::ColorConvertU32ToFloat4(p.logBg));
    ImGui::PushStyleColor(ImGuiCol_Border, ImGui::ColorConvertU32ToFloat4(p.border));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, px(rounding));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(14.0f), px(12.0f)));
    ImGui::BeginChild(id, size, ImGuiChildFlags_Borders);
}

void endSurface() {
    ImGui::EndChild();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);
}

void beginCard(const char* id, const char* title, const ImVec2& size, const char* meta) {
    beginSurface(id, size, 11.0f);

    const Palette& p = palette();
    ImFont* f = fonts().semibold ? fonts().semibold : ImGui::GetFont();
    const float fs = px(10.0f);
    const float t = px(1.5f);
    const float availX = ImGui::GetContentRegionAvail().x;
    const ImVec2 pos = ImGui::GetCursorScreenPos();

    ImGui::Dummy(ImVec2(availX, fs + px(2.0f)));

    ImDrawList* dl = ImGui::GetWindowDrawList();
    trackedText(dl, f, fs, pos, p.dim, title, t);

    if (meta && *meta) {
        const float mw = trackedWidth(f, fs, meta, t);
        trackedText(dl, f, fs, ImVec2(pos.x + availX - mw, pos.y), alpha(p.dim, 170), meta, t);
    }

    const float y = pos.y + fs + px(9.0f);
    const ImVec2 wp = ImGui::GetWindowPos();
    const float ww = ImGui::GetWindowWidth();
    dl->AddLine(ImVec2(wp.x + 1.0f, y), ImVec2(wp.x + ww - 1.0f, y), p.border, 1.0f);
    ImGui::SetCursorScreenPos(ImVec2(pos.x, y + px(10.0f)));
}

void endCard() {
    endSurface();
}

void fieldRow(const char* label, const char* value) {
    ImFont* body = fonts().body ? fonts().body : ImGui::GetFont();
    ImFont* mono = fonts().mono ? fonts().mono : body;
    const Palette& p = palette();
    const float ls = px(12.5f);
    const float vs = px(12.5f);

    // A label and its value should read as one line, not as the two ends of a
    // corridor: the value starts at a fixed gutter and the row keeps its own
    // width on a wide workspace.
    const float gutter = px(190.0f);
    const float rowW = std::min(ImGui::GetContentRegionAvail().x, px(560.0f));

    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float rowH = std::max(ls, vs) + px(7.0f);
    ImGui::Dummy(ImVec2(ImGui::GetContentRegionAvail().x, rowH));

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float baseline = pos.y + px(3.0f);
    dl->AddText(body, ls, ImVec2(pos.x, baseline), p.dim, label);

    const ImVec2 vs2 = mono->CalcTextSizeA(vs, FLT_MAX, 0.0f, value);
    dl->AddText(mono, vs, ImVec2(pos.x + std::min(gutter, rowW - vs2.x), baseline),
                p.textSoft, value);
}

void textField(const char* label, char* buffer, int capacity, const char* hint) {
    const Palette& p = palette();
    sectionLabel(label);
    ImGui::Dummy(ImVec2(0.0f, px(4.0f)));

    const float width = ImGui::GetContentRegionAvail().x;
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImGui::ColorConvertU32ToFloat4(rgba(14, 8, 10)));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImGui::ColorConvertU32ToFloat4(rgba(20, 11, 14)));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImGui::ColorConvertU32ToFloat4(rgba(20, 11, 14)));
    ImGui::PushStyleColor(ImGuiCol_Border, ImGui::ColorConvertU32ToFloat4(p.border));
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(p.text));
    ImGui::PushStyleColor(ImGuiCol_TextDisabled, ImGui::ColorConvertU32ToFloat4(p.dim));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, px(7.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(px(10.0f), px(7.0f)));
    ImGui::PushFont(bodyFont(), px(12.5f));
    ImGui::SetNextItemWidth(width);
    ImGui::InputTextWithHint("##field", hint != nullptr ? hint : "", buffer,
                             static_cast<std::size_t>(capacity));
    ImGui::PopFont();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(6);
}

bool sliderRowRet(const char* label, float* value, float lo, float hi,
                  const char* format) {
    const Palette& p = palette();
    const float rowH = px(30.0f);
    const float labelW = px(158.0f);
    const float valueW = px(64.0f);
    const float trackH = px(4.0f);
    const float grabW = px(8.0f);
    const float grabH = px(16.0f);

    const float width = ImGui::GetContentRegionAvail().x;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float trackX = pos.x + labelW;
    const float trackW = std::max(px(60.0f), width - labelW - valueW - px(6.0f));
    const float midY = pos.y + rowH * 0.5f;

    ImGui::PushID(label);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 ts0 = bodyFont()->CalcTextSizeA(px(12.5f), FLT_MAX, 0.0f, label);
    dl->AddText(bodyFont(), px(12.5f),
                ImVec2(pos.x, pos.y + (rowH - ts0.y) * 0.5f), p.textSoft, label);

    // Track and grab are hand drawn; ImGui's slider chrome is far too heavy
    // next to the loader's hairlines.
    ImGui::SetCursorScreenPos(ImVec2(trackX, pos.y));
    ImGui::InvisibleButton("##track", ImVec2(trackW, rowH));
    const bool active = ImGui::IsItemActive();
    const bool hovered = ImGui::IsItemHovered();
    const float before = *value;
    if (active) {
        const float mx = ImGui::GetIO().MousePos.x;
        const float nt = std::clamp((mx - trackX) / trackW, 0.0f, 1.0f);
        *value = lo + nt * (hi - lo);
    }

    const ImVec2 t0{ trackX, midY - trackH * 0.5f };
    const ImVec2 t1{ trackX + trackW, midY + trackH * 0.5f };
    const float t = (hi > lo) ? std::clamp((*value - lo) / (hi - lo), 0.0f, 1.0f) : 0.0f;
    const float grabX = trackX + t * trackW;

    dl->AddRectFilled(t0, t1, rgba(20, 11, 14), trackH * 0.5f);
    dl->AddRectFilled(t0, ImVec2(grabX, t1.y), p.accentA, trackH * 0.5f);
    dl->AddRect(ImVec2(t0.x, t0.y), ImVec2(t1.x, t1.y),
                (hovered || active) ? p.borderHi : p.border, trackH * 0.5f);

    const ImVec2 g0{ grabX - grabW * 0.5f, midY - grabH * 0.5f };
    const ImVec2 g1{ grabX + grabW * 0.5f, midY + grabH * 0.5f };
    dl->AddRectFilled(g0, g1, (hovered || active) ? p.goldHi : p.gold, px(2.0f));

    char text[48];
    std::snprintf(text, sizeof(text), format, *value);
    const float fs = px(12.5f);
    const ImVec2 ts = monoFont()->CalcTextSizeA(fs, FLT_MAX, 0.0f, text);
    dl->AddText(monoFont(), fs,
                ImVec2(pos.x + width - ts.x, pos.y + (rowH - ts.y) * 0.5f),
                active ? p.text : p.textSoft, text);

    // Close the row: a zero-height item at its foot keeps the parent's
    // content bounds honest after the label was painted straight to the list.
    ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y + rowH + ImGui::GetStyle().ItemSpacing.y));
    ImGui::Dummy(ImVec2(width, 0.0f));
    ImGui::PopID();

    return active && *value != before;
}

void sliderRow(const char* label, float* value, float lo, float hi,
               const char* format) {
    (void)sliderRowRet(label, value, lo, hi, format);
}

bool toggle(const char* id, bool* value) {
    ImGui::PushID(id);
    const float s = px(18.0f);
    const bool pressed = ImGui::InvisibleButton("##toggle", ImVec2(s, s));
    if (pressed) *value = !*value;

    const ImVec2 pos = ImGui::GetItemRectMin();
    const ImVec2 br{ pos.x + s, pos.y + s };
    const float r = px(5.0f);
    const bool on = *value;
    const bool hovered = ImGui::IsItemHovered();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const Palette& p = palette();
    dl->AddRectFilled(pos, br, on ? p.accentA : rgba(20, 11, 14), r);
    dl->AddRect(pos, br, on ? p.goldHi : (hovered ? p.borderHi : p.border), r);

    if (on) {
        const ImU32 ink = p.ink;
        dl->AddLine(ImVec2(pos.x + s * 0.27f, pos.y + s * 0.53f),
                    ImVec2(pos.x + s * 0.44f, pos.y + s * 0.70f), ink, px(1.7f));
        dl->AddLine(ImVec2(pos.x + s * 0.44f, pos.y + s * 0.70f),
                    ImVec2(pos.x + s * 0.75f, pos.y + s * 0.31f), ink, px(1.7f));
    }

    ImGui::PopID();
    return pressed;
}

void toggleRow(const char* label, bool* value) {
    const float rowH = px(28.0f);
    const float s = px(18.0f);

    ImGui::PushID(label);
    const bool pressed = ImGui::InvisibleButton(
        "##row", ImVec2(ImGui::GetContentRegionAvail().x, rowH));
    const bool hovered = ImGui::IsItemHovered();
    if (pressed) *value = !*value;

    const ImVec2 pos = ImGui::GetItemRectMin();
    const ImVec2 br = ImGui::GetItemRectMax();
    const Palette& p = palette();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    if (hovered) {
        dl->AddRectFilled(ImVec2(pos.x - px(6.0f), pos.y),
                          ImVec2(br.x + px(6.0f), br.y), p.cardHi, px(6.0f));
    }

    const ImVec2 ts = bodyFont()->CalcTextSizeA(px(12.5f), FLT_MAX, 0.0f, label);
    dl->AddText(bodyFont(), px(12.5f),
                ImVec2(pos.x, pos.y + (rowH - ts.y) * 0.5f), p.textSoft, label);

    // Toggle square pinned to the right edge of the row.
    const ImVec2 tp{ br.x - s, pos.y + (rowH - s) * 0.5f };
    const ImVec2 tb{ tp.x + s, tp.y + s };
    const bool on = *value;
    dl->AddRectFilled(tp, tb, on ? p.accentA : rgba(20, 11, 14), px(5.0f));
    dl->AddRect(tp, tb, on ? p.goldHi : (hovered ? p.borderHi : p.border), px(5.0f));
    if (on) {
        dl->AddLine(ImVec2(tp.x + s * 0.27f, tp.y + s * 0.53f),
                    ImVec2(tp.x + s * 0.44f, tp.y + s * 0.70f), p.ink, px(1.7f));
        dl->AddLine(ImVec2(tp.x + s * 0.44f, tp.y + s * 0.70f),
                    ImVec2(tp.x + s * 0.75f, tp.y + s * 0.31f), p.ink, px(1.7f));
    }

    ImGui::PopID();
}

bool tab(const char* label, bool active) {
    const float fs = px(12.5f);
    ImFont* f = bodyFont();
    const ImVec2 ts = f->CalcTextSizeA(fs, FLT_MAX, 0.0f, label);
    const float w = ts.x + px(4.0f);
    const float h = px(26.0f);

    ImGui::PushID(label);
    const bool pressed = ImGui::InvisibleButton("##tab", ImVec2(w, h));
    const bool hovered = ImGui::IsItemHovered();
    ImGui::PopID();

    const ImVec2 pos = ImGui::GetItemRectMin();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const Palette& p = palette();

    dl->AddText(f, fs, ImVec2(pos.x + px(2.0f), pos.y + (h - ts.y) * 0.5f),
                active ? p.goldHi : (hovered ? p.text : p.textSoft), label);

    if (active) {
        dl->AddRectFilled(ImVec2(pos.x + px(2.0f), pos.y + h - px(2.0f)),
                          ImVec2(pos.x + w - px(2.0f), pos.y + h), p.gold, px(1.0f));
    }

    return pressed;
}

void searchBox(char* buffer, int capacity, const char* hint) {
    const float h = px(30.0f);
    const float width = ImGui::GetContentRegionAvail().x;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const ImVec2 br{ pos.x + width, pos.y + h };
    const Palette& p = palette();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(pos, br, rgba(14, 8, 10), px(7.0f));
    dl->AddRect(pos, br, p.border, px(7.0f));

    // Magnifier: a ring and a short handle, drawn on the 16 px grid.
    const ImVec2 c{ pos.x + px(14.0f), pos.y + h * 0.5f };
    dl->AddCircle(c, px(4.5f), p.dim, 16, px(1.3f));
    dl->AddLine(ImVec2(c.x + px(3.4f), c.y + px(3.4f)),
                ImVec2(c.x + px(6.0f), c.y + px(6.0f)), p.dim, px(1.3f));

    ImGui::SetCursorScreenPos(ImVec2(pos.x + px(26.0f), pos.y + px(5.0f)));
    ImGui::PushFont(bodyFont(), px(12.0f));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, px(5.0f)));
    ImGui::SetNextItemWidth(width - px(32.0f));
    ImGui::InputTextWithHint("##navSearch", hint, buffer,
                             static_cast<std::size_t>(capacity));
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(4);
    ImGui::PopFont();

    ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y + h + ImGui::GetStyle().ItemSpacing.y));
}

void glyph(int id, ImDrawList* dl, const ImVec2& c, float s, ImU32 col) {
    if (!dl || s <= 1.0f) return;
    const float t = std::max(1.0f, s * 0.11f);   // stroke weight
    const float r = s * 0.36f;                   // half extent

    switch (id) {
    case 0: { // four tiles
        const float q = r * 0.78f;
        dl->AddRect(ImVec2(c.x - r, c.y - r), ImVec2(c.x - r + q, c.y - r + q), col, s * 0.08f, 0, t);
        dl->AddRect(ImVec2(c.x + r - q, c.y - r), ImVec2(c.x + r, c.y - r + q), col, s * 0.08f, 0, t);
        dl->AddRect(ImVec2(c.x - r, c.y + r - q), ImVec2(c.x - r + q, c.y + r), col, s * 0.08f, 0, t);
        dl->AddRect(ImVec2(c.x + r - q, c.y + r - q), ImVec2(c.x + r, c.y + r), col, s * 0.08f, 0, t);
        break;
    }
    case 1: { // eye
        const float hw = r;
        const float hh = r * 0.62f;
        const int seg = 16;
        ImVec2 top[seg + 1];
        for (int i = 0; i <= seg; ++i) {
            const float a = 3.14159265f * (static_cast<float>(i) / seg);
            top[i] = ImVec2(c.x - hw * std::cos(a), c.y - hh * std::sin(a));
        }
        dl->AddPolyline(top, seg + 1, col, 0, t);
        for (int i = 0; i <= seg; ++i) {
            top[i] = ImVec2(c.x - hw * std::cos(3.14159265f * (static_cast<float>(i) / seg)),
                            c.y + hh * std::sin(3.14159265f * (static_cast<float>(i) / seg)));
        }
        dl->AddPolyline(top, seg + 1, col, 0, t);
        dl->AddCircleFilled(c, s * 0.10f, col);
        break;
    }
    case 2: { // cube
        const ImVec2 a{ c.x, c.y - r };
        const ImVec2 b{ c.x + r * 0.9f, c.y - r * 0.5f };
        const ImVec2 cc{ c.x + r * 0.9f, c.y + r * 0.5f };
        const ImVec2 d{ c.x, c.y + r };
        const ImVec2 e{ c.x - r * 0.9f, c.y + r * 0.5f };
        const ImVec2 f{ c.x - r * 0.9f, c.y - r * 0.5f };
        const ImVec2 hex[6]{ a, b, cc, d, e, f };
        dl->AddPolyline(hex, 6, col, ImDrawFlags_Closed, t);
        dl->AddLine(ImVec2(c.x, c.y - r), ImVec2(c.x, c.y + r * 0.1f), col, t);
        dl->AddLine(ImVec2(c.x - r * 0.9f, c.y - r * 0.5f), ImVec2(c.x, c.y + r * 0.1f), col, t);
        dl->AddLine(ImVec2(c.x + r * 0.9f, c.y - r * 0.5f), ImVec2(c.x, c.y + r * 0.1f), col, t);
        break;
    }
    case 3: { // radar sweep
        dl->AddCircle(c, r, col, 24, t);
        dl->AddCircle(c, r * 0.5f, withAlpha(col, 120), 18, t * 0.8f);
        dl->AddLine(c, ImVec2(c.x + r * 0.72f, c.y - r * 0.72f), col, t);
        dl->AddCircleFilled(ImVec2(c.x + r * 0.5f, c.y - r * 0.14f), s * 0.07f, col);
        break;
    }
    case 4: { // stacked plates
        for (int i = 0; i < 3; ++i) {
            const float y = c.y - r * 0.62f + i * r * 0.62f;
            dl->AddEllipse(ImVec2(c.x, y), ImVec2(r, r * 0.34f), col, 0.0f, 20, t);
        }
        break;
    }
    case 5: { // tag
        const ImVec2 a{ c.x - r, c.y - r * 0.72f };
        const ImVec2 b{ c.x + r * 0.2f, c.y - r * 0.72f };
        const ImVec2 d{ c.x + r, c.y };
        const ImVec2 e{ c.x + r * 0.2f, c.y + r * 0.72f };
        const ImVec2 f{ c.x - r, c.y + r * 0.72f };
        const ImVec2 poly[5]{ a, b, d, e, f };
        dl->AddPolyline(poly, 5, col, ImDrawFlags_Closed, t);
        dl->AddCircleFilled(ImVec2(c.x - r * 0.45f, c.y), s * 0.07f, col);
        break;
    }
    default: { // gear-ish: ring + spokes
        dl->AddCircle(c, r * 0.55f, col, 18, t);
        for (int i = 0; i < 6; ++i) {
            const float a = i * 3.14159265f / 3.0f;
            dl->AddLine(ImVec2(c.x + std::cos(a) * r * 0.62f, c.y + std::sin(a) * r * 0.62f),
                        ImVec2(c.x + std::cos(a) * r, c.y + std::sin(a) * r), col, t);
        }
        break;
    }
    }
}

bool navGlyph(int glyphId, const char* label, bool selected) {
    const float h = px(36.0f);
    ImGui::PushID(label);
    const bool pressed = ImGui::InvisibleButton("##nav", ImVec2(ImGui::GetContentRegionAvail().x, h));
    const bool hovered = ImGui::IsItemHovered();
    ImGui::PopID();

    const ImVec2 pos = ImGui::GetItemRectMin();
    const ImVec2 br{ pos.x + ImGui::GetItemRectSize().x, pos.y + h };
    const float r = px(8.0f);
    const Palette& p = palette();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (selected) {
        dl->AddRectFilled(pos, br, alpha(p.gold, 20), r);
        dl->AddRect(pos, br, alpha(p.gold, 46), r);
        dl->AddRectFilled(ImVec2(pos.x + px(1.0f), pos.y + px(9.0f)),
                          ImVec2(pos.x + px(4.0f), pos.y + h - px(9.0f)), p.gold, px(1.5f));
    } else if (hovered) {
        dl->AddRectFilled(pos, br, p.cardHi, r);
    }

    const ImU32 tone = selected ? p.goldHi : (hovered ? p.text : p.dim);
    glyph(glyphId, dl, ImVec2(pos.x + px(20.0f), pos.y + h * 0.5f), px(15.0f), tone);

    ImFont* f = bodyFont();
    const float fs = px(12.5f);
    const ImVec2 ts = f->CalcTextSizeA(fs, FLT_MAX, 0.0f, label);
    dl->AddText(f, fs, ImVec2(pos.x + px(36.0f), pos.y + (h - ts.y) * 0.5f),
                selected ? p.text : (hovered ? p.text : p.textSoft), label);

    return pressed;
}

} // namespace krk::ui
