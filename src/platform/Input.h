#pragma once
//
// platform/Input.h
//
// Per-frame input snapshot — keyboard state (raw virtual-key states) and
// mouse position relative to the client area. DirectInput is unnecessary
// here; ImGui wants the same GetAsyncKeyState/GetCursorPos surface anyway.
//

#include <array>
#include <cstddef>
#include <cstdint>
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

namespace krk::platform {

class Input {
public:
    void BeginFrame(HWND hwnd = nullptr);
    void EndFrame() noexcept;

    bool IsKeyDown(std::uint32_t vk) const noexcept;
    bool WasPressedThisFrame(std::uint32_t vk) const noexcept;
    void OnPressed(std::uint32_t vk) noexcept {
        if (vk < kKeyCount) m_frameKeys[vk] = true;
    }

    float MouseX() const noexcept { return m_mouseX; }
    float MouseY() const noexcept { return m_mouseY; }

    void SetMouse(float x, float y) noexcept { m_mouseX = x; m_mouseY = y; }

private:
    static constexpr std::size_t kKeyCount = 256;
    std::array<bool, kKeyCount> m_frameKeys{};
    std::array<bool, kKeyCount> m_prevKeys{};
    float m_mouseX = 0.0f;
    float m_mouseY = 0.0f;
};

} // namespace krk::platform
