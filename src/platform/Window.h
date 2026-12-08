#pragma once
//
// platform/Window.h
//
// Top-level (transparent) Win32 window host. The class is responsible
// only for window lifecycle, message pump, and the resize callback.
// Rendering and ImGui integration live elsewhere.
//

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

namespace krk::core { class Logger; }

namespace krk::platform {

struct WindowDesc {
    std::wstring title = L"KRUNKEER";
    std::uint32_t width = 1280;
    std::uint32_t height = 720;
    bool          transparent = true; // layered, click-through when not in UI mode
    bool          allowResize = true;
};

class Window {
public:
    using ResizeFn = std::function<void(std::uint32_t, std::uint32_t)>;

    Window() = default;
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;
    ~Window();

    bool create(const WindowDesc& d, ResizeFn onResize, core::Logger& log);
    void destroy() noexcept;

    bool pumpMessages();        // returns false if WM_QUIT seen
    void requestExit() noexcept { m_shouldExit = true; }
    bool shouldExit() const noexcept { return m_shouldExit; }

    HWND hwnd() const noexcept { return m_hwnd; }
    std::uint32_t width()  const noexcept { return m_width; }
    std::uint32_t height() const noexcept { return m_height; }
    bool isTransparent() const noexcept { return m_transparent; }
    void setClickThrough(bool ct) noexcept;

private:
    static LRESULT CALLBACK staticThunk(HWND, UINT, WPARAM, LPARAM);
    LRESULT handleMessage(HWND, UINT, WPARAM, LPARAM);

    HWND m_hwnd = nullptr;
    std::uint32_t m_width = 0, m_height = 0;
    bool m_transparent = false;
    bool m_shouldExit  = false;
    // Caption theming is re-applied once the window is live; DWM overwrites
    // attributes set before it has composed the first frame.
    bool m_captionThemed = false;
    core::Logger* m_log = nullptr;
    ResizeFn m_onResize;
};

} // namespace krk::platform
