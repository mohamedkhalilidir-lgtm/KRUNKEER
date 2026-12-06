#pragma once
//
// render/D3D11Device.h
//
// DX11 device + swap chain lifecycle. Owns render-target/swap-chain
// resources and recreates them on resize.
//
// Present() outcomes are classified rather than discarded: an occluded window
// is reported so the frame loop can throttle instead of spinning, and device
// removal/reset is latched so the owner can rebuild via recoverDevice().
//

#include <cstdint>
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <d3d11.h>
#include <wrl/client.h>

namespace krk::core { class Logger; }

namespace krk::render {

class D3D11Device {
public:
    bool initialize(HWND hwnd, std::uint32_t width, std::uint32_t height,
                    core::Logger& log) noexcept;
    void shutdown() noexcept;

    bool resize(std::uint32_t width, std::uint32_t height) noexcept;

    void beginFrame() noexcept;
    void endFrame() noexcept;

    // True once Present()/ResizeBuffers reported DXGI_ERROR_DEVICE_REMOVED or
    // DXGI_ERROR_DEVICE_RESET. Cleared by initialize()/recoverDevice().
    bool deviceLost() const noexcept { return m_deviceLost; }

    // True when the last Present() was refused by DXGI because the window is
    // minimized or fully covered. Callers should throttle while this holds.
    bool occluded() const noexcept { return m_occluded; }

    // Tear the device down and recreate it at the last known window/size.
    // Returns false when nothing was recorded or the rebuild fails.
    bool recoverDevice() noexcept;

    ID3D11Device*           device()        const noexcept { return m_device.Get(); }
    ID3D11DeviceContext*    context()       const noexcept { return m_context.Get(); }
    IDXGISwapChain*         swapChain()     const noexcept { return m_swapChain.Get(); }
    ID3D11RenderTargetView* backbufferRTV() const noexcept { return m_rtv.Get(); }

private:
    bool createSwapChain() noexcept;
    void releaseRTV() noexcept;

    core::Logger* m_log = nullptr;

    // Recorded so a lost device can be rebuilt without the owner re-supplying
    // the window or the current client size.
    HWND          m_hwnd   = nullptr;
    std::uint32_t m_width  = 0;
    std::uint32_t m_height = 0;

    bool m_deviceLost = false;
    bool m_occluded   = false;

    Microsoft::WRL::ComPtr<ID3D11Device>           m_device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext>    m_context;
    Microsoft::WRL::ComPtr<IDXGISwapChain>         m_swapChain;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_rtv;
};

} // namespace krk::render
