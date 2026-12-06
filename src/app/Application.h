#pragma once
//
// app/Application.h
//
// GUI composition root. Owns core::App plus the platform/render/overlay
// stack and wires the latter in as modules, so startup order, rollback and
// teardown are handled by the same registry that core tests exercise.
//

#include "core/App.h"
#include "platform/Window.h"
#include "render/D3D11Device.h"
#include "render/ImGuiLayer.h"

#include <memory>

namespace krk::features::overlay { class OverlayHost; }

namespace krk::app {

// Declared before Application so modules (constructed during initialize)
// can hold a reference to it.
struct GuiStack {
    platform::Window    window;
    render::D3D11Device device;
    render::ImGuiLayer  imgui;
    std::unique_ptr<features::overlay::OverlayHost> host;
};

class Application {
public:
    explicit Application(core::App::Options options = {});
    ~Application();

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;
    Application(Application&&) = delete;
    Application& operator=(Application&&) = delete;

    // Registers the window, graphics and overlay modules, then initializes
    // them through core::App. On failure everything already started is
    // unwound and the App state becomes Failed.
    core::Status initialize();

    // Runs the frame loop until the window closes. Returns a process exit
    // code. Requires a successful initialize().
    int run();

    void shutdown() noexcept;

    core::App&       app() noexcept { return m_app; }
    const core::App& app() const noexcept { return m_app; }

private:
    core::App m_app;
    GuiStack  m_gui;
};

} // namespace krk::app
