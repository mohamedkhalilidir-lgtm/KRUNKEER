#include "platform/Input.h"

#include <Windows.h>

namespace krk::platform {

void Input::BeginFrame(HWND hwnd) {
    for (std::size_t i = 0; i < kKeyCount; ++i) {
        bool down = (GetAsyncKeyState(static_cast<int>(i)) & 0x8000) != 0;
        m_prevKeys[i] = m_frameKeys[i]; // last-frame down state
        m_frameKeys[i] = down;
    }
    POINT p{};
    if (GetCursorPos(&p)) {
        if (hwnd != nullptr) ScreenToClient(hwnd, &p);
        m_mouseX = static_cast<float>(p.x);
        m_mouseY = static_cast<float>(p.y);
    }
}

void Input::EndFrame() noexcept {
    // Nothing to flush; we keep a 1-frame ring of the raw state.
}

bool Input::IsKeyDown(std::uint32_t vk) const noexcept {
    return vk < kKeyCount ? m_frameKeys[vk] : false;
}

bool Input::WasPressedThisFrame(std::uint32_t vk) const noexcept {
    if (vk >= kKeyCount) return false;
    // press edge = down this frame AND up last frame.
    return m_frameKeys[vk] && !m_prevKeys[vk];
}

} // namespace krk::platform
