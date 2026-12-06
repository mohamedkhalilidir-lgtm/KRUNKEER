#pragma once
//
// platform/Hotkeys.h
//
// Translates Input::WasPressedThisFrame(vk) into semantic events.
// Owns the binding table and lets the user remap in the UI; the actual
// edge detection stays in Input.
//

#include "platform/Input.h"
#include "core/Config.h"
#include <functional>
#include <utility>

namespace krk::platform {

enum class Action {
    ToggleOverlay,
    ToggleEsp,
    ToggleAim,
    ToggleRadar,
    ToggleUi,
    ExitApp,
};

class HotkeyRouter {
public:
    using Callback = std::function<void(Action)>;
    void setCallback(Callback cb) noexcept { m_cb = std::move(cb); }
    void applyBindings(const core::HotkeyBindings& b) noexcept { m_bind = b; }

    // Polled once per frame. Returns the event list (caller can also use
    // the callback). The list is cleared on EndFrame.
    void tick(Input& in) noexcept;

private:
    core::HotkeyBindings m_bind{};
    Callback             m_cb{};
};

} // namespace krk::platform
