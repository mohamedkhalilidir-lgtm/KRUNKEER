#include "render/D3D11Device.h"
#include "core/Logger.h"

#include <cstdio>
#include <dxgi.h>

#pragma comment(lib, "d3d11")
#pragma comment(lib, "dxgi")
#pragma comment(lib, "d3dcompiler")

namespace krk::render {
namespace {

// A removed or reset device cannot be used again; every later call fails.
bool isDeviceLoss(HRESULT hr) noexcept {
    return hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET;
}

// Formats an HRESULT into a caller-provided buffer. Allocation-free so it is
// safe to use inside the noexcept Present path.
void formatHr(char (&out)[16], HRESULT hr) noexcept {
    std::snprintf(out, sizeof(out), "0x%08lX", static_cast<unsigned long>(hr));
}

} // namespace

bool D3D11Device::initialize(HWND hwnd, std::uint32_t width, std::uint32_t height,
                             core::Logger& log) noexcept {
    m_log    = &log;
    m_hwnd   = hwnd;
    m_width  = width;
    m_height = height;
    m_deviceLost = false;
    m_occluded   = false;

    DXGI_SWAP_CHAIN_DESC scd{};
    scd.BufferCount = 2;
    scd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scd.BufferDesc.Width  = width;
    scd.BufferDesc.Height = height;
    scd.BufferDesc.RefreshRate.Numerator = 60;
    scd.BufferDesc.RefreshRate.Denominator = 1;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.OutputWindow = hwnd;
    scd.SampleDesc.Count = 1;
    scd.SampleDesc.Quality = 0;
    scd.Windowed = TRUE;
    scd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
#if defined(_DEBUG)
    flags |= D3D11_CREATE_DEVICE_DEBUG;
#endif

    D3D_FEATURE_LEVEL chosenLevel = D3D_FEATURE_LEVEL_11_0;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
        &chosenLevel, 1, D3D11_SDK_VERSION,
        &scd, m_swapChain.GetAddressOf(),
        m_device.GetAddressOf(), nullptr, m_context.GetAddressOf());
    if (FAILED(hr)) {
        // Hardware often fails for a missing D3D11 GPU; fall back to WARP.
        log.warn("Hardware device failed; retrying with WARP.");
        hr = D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags,
            &chosenLevel, 1, D3D11_SDK_VERSION,
            &scd, m_swapChain.GetAddressOf(),
            m_device.GetAddressOf(), nullptr, m_context.GetAddressOf());
        if (FAILED(hr)) {
            log.error("D3D11CreateDeviceAndSwapChain failed.");
            return false;
        }
    }
    if (!createSwapChain()) return false;
    return true;
}

bool D3D11Device::createSwapChain() noexcept {
    releaseRTV();
    if (!m_swapChain) return false;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> backbuf;
    HRESULT hr = m_swapChain->GetBuffer(0, IID_PPV_ARGS(backbuf.GetAddressOf()));
    if (FAILED(hr)) {
        if (isDeviceLoss(hr)) m_deviceLost = true;
        if (m_log) m_log->error("GetBuffer swap0 failed");
        return false;
    }
    hr = m_device->CreateRenderTargetView(backbuf.Get(), nullptr, m_rtv.GetAddressOf());
    if (FAILED(hr)) {
        if (isDeviceLoss(hr)) m_deviceLost = true;
        if (m_log) m_log->error("CreateRenderTargetView failed");
        return false;
    }
    return true;
}

void D3D11Device::releaseRTV() noexcept { m_rtv.Reset(); }

void D3D11Device::shutdown() noexcept {
    releaseRTV();
    m_swapChain.Reset();
    m_context.Reset();
    m_device.Reset();
    m_log = nullptr;
}

bool D3D11Device::recoverDevice() noexcept {
    if (m_hwnd == nullptr || m_width == 0 || m_height == 0 || m_log == nullptr) {
        return false;
    }
    // initialize() re-records these, so copy them out before the teardown.
    const HWND          hwnd   = m_hwnd;
    const std::uint32_t width  = m_width;
    const std::uint32_t height = m_height;
    core::Logger*       log    = m_log;

    shutdown(); // drops the dead device, context, swap chain and RTV
    m_deviceLost = false;
    m_occluded   = false;
    return initialize(hwnd, width, height, *log);
}

bool D3D11Device::resize(std::uint32_t width, std::uint32_t height) noexcept {
    if (!m_swapChain || width == 0 || height == 0) return false;
    // Record the requested size before touching the swap chain: if
    // ResizeBuffers latches a device loss, recoverDevice() must rebuild at
    // this size rather than the size the dead swap chain still reports.
    m_width  = width;
    m_height = height;
    if (m_context) {
        m_context->OMSetRenderTargets(0, nullptr, nullptr);
        m_context->Flush();
    }
    releaseRTV();
    HRESULT hr = m_swapChain->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0);
    if (FAILED(hr)) {
        // Without latching this, the frame loop would retry a dead swap chain
        // every frame forever; the owner now rebuilds instead.
        if (isDeviceLoss(hr)) m_deviceLost = true;
        if (m_log) m_log->warn("ResizeBuffers failed");
        return false;
    }
    if (!createSwapChain()) return false;
    m_occluded = false;
    return true;
}

void D3D11Device::beginFrame() noexcept {
    if (m_deviceLost || !m_context || !m_rtv) return;
    const float clear[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    m_context->OMSetRenderTargets(1, m_rtv.GetAddressOf(), nullptr);
    m_context->ClearRenderTargetView(m_rtv.Get(), clear);
}

void D3D11Device::endFrame() noexcept {
    if (!m_swapChain || m_deviceLost) return;

    const HRESULT hr = m_swapChain->Present(1, 0); // 1 = vsync

    if (hr == DXGI_STATUS_OCCLUDED) {
        // Minimized or fully covered: Present returns immediately instead of
        // blocking on vblank, so the caller has to throttle the frame loop or
        // it will spin at 100% CPU. Not a device failure.
        m_occluded = true;
        return;
    }
    m_occluded = false;

    if (FAILED(hr)) {
        m_deviceLost = true;
        if (m_log) {
            char present[16]{};
            char reason[16]{};
            formatHr(present, hr);
            formatHr(reason, m_device.Get() ? m_device->GetDeviceRemovedReason() : hr);
            char message[160]{};
            std::snprintf(message, sizeof(message),
                          "Present failed (%s), device removal reason %s; rebuilding device",
                          present, reason);
            m_log->error(message);
        }
    }
}

} // namespace krk::render
