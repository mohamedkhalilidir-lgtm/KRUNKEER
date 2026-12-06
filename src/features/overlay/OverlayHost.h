#pragma once
//
// features/overlay/OverlayHost.h
//
// Binder between the App, the ImGui layer, the synthetic feed, and the
// feature panels. Dependencies are injected by reference at construction
// (no owning raw pointers, no null checks in the frame path).
//

#include "core/App.h"
#include "core/Error.h"
#include "core/Math.h"
#include "data/DataLoader.h"
#include "features/aim/AimAssist.h"
#include "features/esp/EspRenderer.h"
#include "features/radar/RadarPanel.h"
#include "platform/Hotkeys.h"
#include "platform/Input.h"
#include "platform/SystemInfo.h"
#include "platform/Window.h"
#include "render/D3D11Device.h"
#include "render/ImGuiLayer.h"

#include <imgui.h>

namespace krk::features::overlay {

using core::Vec2;

struct RuntimeToggles {
    bool esp   = true;
    bool aim   = true;
    bool radar = true;
    bool ui    = true; // controls/settings window
};

class OverlayHost {
public:
    OverlayHost(core::App& app,
                platform::Window& win,
                render::D3D11Device& dev,
                render::ImGuiLayer& imgui);
    ~OverlayHost();

    OverlayHost(const OverlayHost&) = delete;
    OverlayHost& operator=(const OverlayHost&) = delete;

    core::Status initialize();
    void shutdown() noexcept;

    // One frame: tick inputs, advance feed, draw overlays, present.
    void onFrame();

    RuntimeToggles& toggles() noexcept { return m_t; }

private:
    void handleHotkey(platform::Action a);
    void drawOverlay();
    void drawSettingsControls();
    void drawPremiumShell();

    core::App&           m_app;
    platform::Window&    m_win;
    render::D3D11Device& m_dev;
    render::ImGuiLayer&  m_imgui;

    data::DataLoader       m_loader;
    platform::HotkeyRouter m_router;
    platform::Input        m_input;
    platform::SystemInfo   m_sys;

    int   m_page      = 0;
    float m_dtSeconds = 1.0f / 60.0f;
    Vec2  m_smoothedCursor{ 0.0f, 0.0f };

    RuntimeToggles m_t{};
    bool           m_initialized = false;
};

} // namespace krk::features::overlay
