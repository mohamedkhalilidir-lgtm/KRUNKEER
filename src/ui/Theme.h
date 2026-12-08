#pragma once
//
// ui/Theme.h
//
// The visual language of the overlay: one palette, one type ramp, and the
// hand-drawn primitives the shell is assembled from.
//
// Everything here is shared with the loader (krunkо/Program.cs) so the
// in-game shell and the standalone loader read as one product: oxblood
// ground, gold accents, tracked uppercase micro-labels, flat cards with a
// single hairline, and the KRUNKER mark drawn as vectors.
//
// Pure helpers (palette values, width clamps) touch no ImGui state and are
// safe to use from tests without a context.
//

#include "core/Config.h"
#include <imgui.h>

namespace krk::ui {

// ---------------------------------------------------------------------------
// Palette
// ---------------------------------------------------------------------------
// ImU32 because every primitive below paints into a draw list; the few ImGui
// style slots that want an ImVec4 are converted at the call site.
struct Palette {
    ImU32 bgTop;      // window wash, top
    ImU32 bgBot;      // window wash, bottom
    ImU32 card;       // raised surface
    ImU32 cardHi;     // hover / header surface
    ImU32 logBg;      // card body, flat
    ImU32 border;     // hairline
    ImU32 borderHi;   // hover hairline
    ImU32 text;       // primary type
    ImU32 textSoft;   // secondary type
    ImU32 dim;        // micro-labels, disabled
    ImU32 gold;       // mark, wordmark
    ImU32 goldHi;     // highlight gold
    ImU32 goldDeep;   // shadow gold
    ImU32 accentA;    // rails, primary fill
    ImU32 accentB;    // rails, gradient end
    ImU32 ok;         // online, live
    ImU32 err;        // failures
    ImU32 ink;        // type on gold
};

const Palette& palette() noexcept;

ImU32 rgba(int r, int g, int b, int a = 255) noexcept;

// Replace the alpha channel of an existing packed colour.
ImU32 withAlpha(ImU32 c, int a) noexcept;

// ---------------------------------------------------------------------------
// Type
// ---------------------------------------------------------------------------
// Four files, five roles. Sizes are requested per draw through PushFont() and
// AddText(), so one face covers every step of the ramp.
struct Fonts {
    ImFont* body     = nullptr; // Segoe UI
    ImFont* semibold = nullptr; // Segoe UI Semibold — titles, buttons
    ImFont* serif    = nullptr; // Georgia Bold — the K in the mark
    ImFont* mono     = nullptr; // Consolas — numbers, readouts
};

Fonts& fonts() noexcept;

// Never-null accessors: fall back to whatever ImGui has current.
ImFont* bodyFont() noexcept;
ImFont* semiFont() noexcept;
ImFont* monoFont() noexcept;

// Called once, after the ImGui context exists. Missing font files fall back to
// the built-in face one role at a time, so a stripped Windows install still
// renders — just plainer.
void loadFonts() noexcept;

// ---------------------------------------------------------------------------
// Style
// ---------------------------------------------------------------------------
ImVec4 ToIm(const core::Color4& c) noexcept;
ImVec4 mix(ImVec4 a, ImVec4 b, float t) noexcept;

// Palettes and metrics. `scale` is the user's UI scale: fonts scale through
// style.FontScaleMain, everything else through these numbers.
void applyDark(const core::Color4& bg, float scale = 1.0f) noexcept;

// ---------------------------------------------------------------------------
// Pure layout helpers
// ---------------------------------------------------------------------------
float sidebarWidth(float displayWidth) noexcept;
float cardHeaderHeight() noexcept;

// Current UI scale (set by applyDark) and a metric scaler for the shell.
float scale() noexcept;
float sp(float v) noexcept;

// ---------------------------------------------------------------------------
// Primitives
// ---------------------------------------------------------------------------
// The mark: oxblood squircle, gold Didone K, one sweep across the base.
void mark(ImDrawList* dl, const ImVec2& topLeft, float size) noexcept;

float trackedWidth(ImFont* f, float size, const char* text, float track) noexcept;
void  trackedText(ImDrawList* dl, ImFont* f, float size, const ImVec2& pos,
                  ImU32 col, const char* text, float track) noexcept;

// Uppercase micro-label at the cursor (advances layout).
void sectionLabel(const char* text, float track = 1.6f);

// Chip: small rounded tag, e.g. the version.
void chip(const char* text);
float chipWidth(const char* text) noexcept;
float chipHeight() noexcept;

// Status pill: dot + tracked label.
void pill(const char* text, bool on);
float pillWidth(const char* text) noexcept;

// Buttons. Both return true on click and reserve `size` at the cursor.
bool primaryButton(const char* label, const ImVec2& size);
bool ghostButton(const char* label, const ImVec2& size);

// Checkbox at the body size (stock ImGui would use the raw default size).
bool check(const char* label, bool* value);

// Sidebar navigation row: gold bar + tinted fill when selected. `index` is a
// short right-aligned marker (e.g. "03") and may be null.
bool navItem(const char* label, bool selected, const char* index = nullptr);

// Sidebar row with a drawn glyph: 0 tiles, 1 eye, 2 cube, 3 radar, 4 stack,
// 5 tag, 6 gear. Used by the main rail.
bool navGlyph(int glyphId, const char* label, bool selected);

// Small square toggle. Returns true when the user flips it.
bool toggle(const char* id, bool* value);

// Control rows: dim label on the left, control pinned to the right edge.
void toggleRow(const char* label, bool* value);
void sliderRow(const char* label, float* value, float lo, float hi,
               const char* format);
// Same row, reporting whether the drag moved the value this frame.
bool sliderRowRet(const char* label, float* value, float lo, float hi,
                  const char* format);

// Underlined text tab. Returns true on click.
bool tab(const char* label, bool active);

// Frameless search field with a magnifier, filtered input.
void searchBox(char* buffer, int capacity, const char* hint);

// Simple vector icons, 16 px grid scaled by `size`.
void glyph(int id, ImDrawList* dl, const ImVec2& center, float size, ImU32 col);

// Card: bordered surface with a tracked header and a hairline under it.
// `meta` is right-aligned in the header, dim.
void beginSurface(const char* id, const ImVec2& size, float rounding = 13.0f);
void endSurface();

void beginCard(const char* id, const char* title, const ImVec2& size,
               const char* meta = nullptr);
void endCard();

// One-line labelled value row: dim label left, value right.
void fieldRow(const char* label, const char* value);

// Bordered text input with the section label above it.
void textField(const char* label, char* buffer, int capacity, const char* hint);

} // namespace krk::ui
