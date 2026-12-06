#include "app/Application.h"

#include "core/Logger.h"
#include "features/overlay/OverlayHost.h"

#include <chrono>
#include <cstdint>
#include <string>
#include <utility>

namespace krk::app {
namespace {

// A driver that keeps dropping the device is not going to recover on its own;
// stop rebuilding after this many attempts and let the process exit cleanly.
constexpr int kMaxDeviceRecoveries = 3;

// How long an occluded or minimized window may block before the loop re-checks
// state. Present() returns immediately when occluded, so this wait is what
// keeps the process off the CPU while the window is hidden.
constexpr DWORD kOccludedWaitMs = 100;

// --- Modules -------------------------------------------------------------
// Each one owns exactly one slice of the GUI stack and reports failures as
// Status values. Order matters: window -> graphics -> overlay.

class WindowModule final : public core::IModule {
public:
    explicit WindowModule(GuiStack& gui) : m_gui(gui) {}

    std::string_view name() const noexcept override { return "platform.window"; }

    core::Status initialize(core::ModuleContext& ctx) override {
        platform::WindowDesc desc{};
        desc.title       = L"KRUNKEER";
        desc.width       = 1280;
        desc.height      = 720;
        desc.transparent = false; // windowed during dev; true for click-through overlay
        desc.allowResize = true;

        if (!m_gui.window.create(desc, {}, ctx.log)) {
            return core::Status(core::ErrorCode::ModuleFailure,
                                "Win32 window creation failed");
        }
        return core::Status::ok();
    }

    void shutdown() noexcept override { m_gui.window.destroy(); }

private:
    GuiStack& m_gui;
};

class GraphicsModule final : public core::IModule {
public:
    explicit GraphicsModule(GuiStack& gui) : m_gui(gui) {}

    std::string_view name() const noexcept override { return "render.d3d11"; }

    core::Status initialize(core::ModuleContext& ctx) override {
        if (!m_gui.device.initialize(m_gui.window.hwnd(),
                                     m_gui.window.width(),
                                     m_gui.window.height(),
                                     ctx.log)) {
            return core::Status(core::ErrorCode::ModuleFailure,
                                "Direct3D 11 device creation failed");
        }
        if (!m_gui.imgui.initialize(m_gui.window.hwnd(), m_gui.device)) {
            // Roll back the half-initialized module ourselves; the registry
            // never records a module that returned failure.
            m_gui.device.shutdown();
            return core::Status(core::ErrorCode::ModuleFailure,
                                "ImGui backend initialization failed");
        }
        return core::Status::ok();
    }

    void shutdown() noexcept override {
        m_gui.imgui.shutdown();
        m_gui.device.shutdown();
    }

private:
    GuiStack& m_gui;
};

class OverlayModule final : public core::IModule {
public:
    explicit OverlayModule(GuiStack& gui) : m_gui(gui) {}

    std::string_view name() const noexcept override { return "features.overlay"; }

    core::Status initialize(core::ModuleContext& ctx) override {
        m_gui.host = std::make_unique<features::overlay::OverlayHost>(
            ctx.app, m_gui.window, m_gui.device, m_gui.imgui);

        const core::Status status = m_gui.host->initialize();
        if (!status) {
            m_gui.host.reset();
            return status;
        }
        return core::Status::ok();
    }

    void shutdown() noexcept override {
        if (m_gui.host) {
            m_gui.host->shutdown();
            m_gui.host.reset();
        }
    }

private:
    GuiStack& m_gui;
};

} // namespace

// --- Application ---------------------------------------------------------

Application::Application(core::App::Options options)
    : m_app(std::move(options)) {}

Application::~Application() {
    shutdown();
}

core::Status Application::initialize() {
    if (auto status = m_app.addModule(std::make_unique<WindowModule>(m_gui)); !status) {
        return status;
    }
    if (auto status = m_app.addModule(std::make_unique<GraphicsModule>(m_gui)); !status) {
        return status;
    }
    if (auto status = m_app.addModule(std::make_unique<OverlayModule>(m_gui)); !status) {
        return status;
    }
    return m_app.initialize();
}

int Application::run() {
    if (m_app.state() != core::AppState::Initialized) {
        m_app.logger().error("Application::run() called before a successful initialize()");
        return 1;
    }

    m_app.markRunning();

    std::uint32_t lastWidth  = m_gui.window.width();
    std::uint32_t lastHeight = m_gui.window.height();
    int deviceRecoveries = 0;
    auto lastRecovery = std::chrono::steady_clock::time_point{};

    // The GPU dropped the device (TDR, driver update, reset). Tear the ImGui
    // backend down first so it releases objects owned by the dead device,
    // then rebuild and re-bind. A driver that keeps failing is not going to
    // recover, so give up after a few attempts. Returns false when the loop
    // must exit.
    auto tryRecover = [&]() -> bool {
        const auto now = std::chrono::steady_clock::now();
        // Three unrelated driver resets spread over a session are not a
        // rebuild loop; grant a fresh budget once things have been stable.
        if (lastRecovery != std::chrono::steady_clock::time_point{} &&
            now - lastRecovery > std::chrono::seconds(60)) {
            deviceRecoveries = 0;
        }
        if (++deviceRecoveries > kMaxDeviceRecoveries) {
            m_app.logger().error("D3D11 device lost repeatedly; giving up");
            return false;
        }
        m_app.logger().warn("D3D11 device lost; rebuilding (attempt " +
                            std::to_string(deviceRecoveries) + " of " +
                            std::to_string(kMaxDeviceRecoveries) + ")");

        m_gui.imgui.shutdown();
        if (!m_gui.device.recoverDevice() ||
            !m_gui.imgui.initialize(m_gui.window.hwnd(), m_gui.device)) {
            m_app.logger().error("D3D11 device recovery failed; exiting");
            return false;
        }
        lastRecovery = std::chrono::steady_clock::now();
        lastWidth  = m_gui.window.width();
        lastHeight = m_gui.window.height();
        return true;
    };

    while (!m_gui.window.shouldExit()) {
        if (!m_gui.window.pumpMessages()) break;

        const std::uint32_t width  = m_gui.window.width();
        const std::uint32_t height = m_gui.window.height();
        if (width > 0 && height > 0 && (width != lastWidth || height != lastHeight)) {
            if (m_gui.device.resize(width, height)) {
                m_gui.imgui.onDeviceChanged();
                lastWidth  = width;
                lastHeight = height;
            }
        }

        // A failed ResizeBuffers can latch device loss; do not render a frame
        // against the dead device. Recover before onFrame() in that case.
        if (m_gui.device.deviceLost()) {
            if (!tryRecover()) break;
            continue;
        }

        if (m_gui.host) {
            m_gui.host->onFrame();
        }

        // Present() can also latch device loss; recover immediately after the
        // frame instead of rendering another one against the dead device.
        if (m_gui.device.deviceLost()) {
            if (!tryRecover()) break;
            continue;
        }

        // Minimized or occluded: Present returns immediately, so without a
        // wait this loop would burn a core. Block until input arrives or the
        // timeout expires; restoring the window wakes the queue instantly.
        if (m_gui.device.occluded() || width == 0 || height == 0) {
            ::MsgWaitForMultipleObjectsEx(0, nullptr, kOccludedWaitMs,
                                          QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        }
    }

    m_app.logger().info("Frame loop exited");
    return 0;
}

void Application::shutdown() noexcept {
    // App::shutdown() runs modules in reverse order and persists the
    // profile; it is idempotent, so the destructor is safe to reach twice.
    m_app.shutdown();
}

} // namespace krk::app
