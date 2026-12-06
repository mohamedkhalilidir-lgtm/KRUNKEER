#pragma once
//
// render/ImGuiLayer.h
//
// ImGui context lifecycle. Calls back into D3D11Device for the underlying
// device/swap-chain during onframe handoff.
//

#include "render/D3D11Device.h"
#include <cstdint>

namespace krk::render {

class ImGuiLayer {
public:
    bool initialize(HWND hwnd, D3D11Device& dev) noexcept;
    void shutdown() noexcept;

    void beginFrame(std::uint32_t width, std::uint32_t height) noexcept;
    void render() noexcept;
    void endFrame() noexcept;

    // Recreate backend device objects after swap-chain resize.
    void onDeviceChanged() noexcept;

    // Forwarded text input handler for the Win32 backend (char input).
    void addInputCharacter(unsigned int c) noexcept;

private:
    bool m_initialized = false;
};

} // namespace krk::render
