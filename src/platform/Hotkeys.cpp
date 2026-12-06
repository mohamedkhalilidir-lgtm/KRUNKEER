#include "platform/Hotkeys.h"

namespace krk::platform {

void HotkeyRouter::tick(Input& in) noexcept {
    auto fire = [&](std::uint32_t vk, Action a) {
        if (in.WasPressedThisFrame(vk) && m_cb) m_cb(a);
    };
    fire(m_bind.toggleOverlay, Action::ToggleOverlay);
    fire(m_bind.toggleEsp,     Action::ToggleEsp);
    fire(m_bind.toggleAim,     Action::ToggleAim);
    fire(m_bind.toggleRadar,   Action::ToggleRadar);
    fire(m_bind.toggleUi,      Action::ToggleUi);
    fire(m_bind.exitApp,       Action::ExitApp);
}

} // namespace krk::platform
