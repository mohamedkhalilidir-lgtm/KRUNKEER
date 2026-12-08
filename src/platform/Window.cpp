#include "platform/Window.h"
#include "core/Logger.h"
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <utility>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(
    HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

namespace krk::platform {

namespace {

// Paint the OS caption in the shell's own colours. DWMWA_* lives in dwmapi,
// which is loaded on demand so the executable keeps its static imports.
void applyDarkCaption(HWND hwnd, core::Logger& log) {
    using DwmSetWindowAttributeFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);

    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (dwm == nullptr) {
        log.warn("dwmapi not loaded; caption stays system coloured");
        return;
    }
    auto setAttr = reinterpret_cast<DwmSetWindowAttributeFn>(
        GetProcAddress(dwm, "DwmSetWindowAttribute"));
    if (setAttr == nullptr) {
        log.warn("DwmSetWindowAttribute missing; caption stays system coloured");
        FreeLibrary(dwm);
        return;
    }

    const BOOL dark = TRUE;
    // 20 is the modern attribute; 19 was used on the first Win10 builds.
    HRESULT hr = setAttr(hwnd, 20, &dark, sizeof(dark));
    if (FAILED(hr)) hr = setAttr(hwnd, 19, &dark, sizeof(dark));

    // COLORREF is 0x00BBGGRR, so these read as the shell's card and gold.
    const COLORREF caption = RGB(24, 12, 16);   // card
    const COLORREF text    = RGB(243, 236, 228); // text
    const COLORREF border  = RGB(48, 27, 33);    // border
    const HRESULT hrCap = setAttr(hwnd, 35, &caption, sizeof(caption));
    const HRESULT hrTxt = setAttr(hwnd, 36, &text, sizeof(text));
    const HRESULT hrBor = setAttr(hwnd, 34, &border, sizeof(border));

    // The frame has already been composed by the time we get here, so ask DWM
    // for a non-client refresh rather than waiting for the next activation.
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE |
                     SWP_FRAMECHANGED);

    if (auto flush = reinterpret_cast<HRESULT(WINAPI*)()>(
            GetProcAddress(dwm, "DwmFlush"))) {
        (void)flush();
    }

    log.info("Dark caption: dark=0x" + std::to_string(static_cast<unsigned long>(hr)) +
             " bg=0x" + std::to_string(static_cast<unsigned long>(hrCap)) +
             " text=0x" + std::to_string(static_cast<unsigned long>(hrTxt)) +
             " border=0x" + std::to_string(static_cast<unsigned long>(hrBor)));

    FreeLibrary(dwm);
}

} // namespace

Window::~Window() { destroy(); }

bool Window::create(const WindowDesc& d, ResizeFn onResize, core::Logger& log) {
    m_onResize = std::move(onResize);
    m_log = &log;
    m_width = d.width;
    m_height = d.height;
    m_transparent = d.transparent;

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = &Window::staticThunk;
    wc.hInstance     = GetModuleHandleW(nullptr);
    wc.hCursor       = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    wc.lpszClassName = L"KRUNKEER_WND";
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        log.error("RegisterClassEx failed");
        return false;
    }

    DWORD style = WS_OVERLAPPEDWINDOW;
    DWORD exStyle = 0;
    if (m_transparent) {
        // Layered + click-through by default; flipped during UI interaction.
        exStyle = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST;
        if (!d.allowResize) style = WS_POPUP;
    }
    if (d.allowResize) style |= WS_SIZEBOX | WS_MAXIMIZEBOX;

    RECT rc{ 0, 0, static_cast<LONG>(m_width), static_cast<LONG>(m_height) };
    AdjustWindowRectEx(&rc, style, FALSE, exStyle);

    m_hwnd = CreateWindowExW(exStyle, wc.lpszClassName, d.title.c_str(), style,
                              CW_USEDEFAULT, CW_USEDEFAULT,
                              rc.right - rc.left, rc.bottom - rc.top,
                              nullptr, nullptr, wc.hInstance, this);
    if (m_hwnd == nullptr) {
        log.error("CreateWindowEx failed");
        return false;
    }

    // Belt and braces: some shell/DPI configurations drop the title passed to
    // CreateWindowExW, which leaves a nameless entry in the taskbar.
    if (!d.title.empty()) {
        SetWindowTextW(m_hwnd, d.title.c_str());
    }

    // Layering is only wanted for the click-through overlay mode. Applying a
    // colour key to an opaque window also disables DWM caption theming.
    if (m_transparent) {
        SetLayeredWindowAttributes(m_hwnd, RGB(0, 0, 0), 0, LWA_COLORKEY);
    }
    ShowWindow(m_hwnd, SW_SHOW);
    UpdateWindow(m_hwnd);
    // Applied after the frame exists: DWM ignores the attribute on a window it
    // has never composed.
    applyDarkCaption(m_hwnd, log);

    wchar_t appliedTitle[128]{};
    const int appliedLen = GetWindowTextW(m_hwnd, appliedTitle, 128);
    log.info("Window created " + std::to_string(m_width) + "x" + std::to_string(m_height) +
             (m_transparent ? " (transparent)" : " (windowed)") +
             ", title length " + std::to_string(appliedLen));
    return true;
}

void Window::destroy() noexcept {
    if (m_hwnd) {
        DestroyWindow(m_hwnd);
        m_hwnd = nullptr;
    }
}

void Window::setClickThrough(bool ct) noexcept {
    if (!m_hwnd || !m_transparent) return;
    LONG ex = GetWindowLongW(m_hwnd, GWL_EXSTYLE);
    if (ct) ex |=  WS_EX_TRANSPARENT;
    else    ex &= ~WS_EX_TRANSPARENT;
    SetWindowLongW(m_hwnd, GWL_EXSTYLE, ex);
}

bool Window::pumpMessages() {
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            m_shouldExit = true;
            return false;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return !m_shouldExit;
}

LRESULT CALLBACK Window::staticThunk(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(l);
        SetWindowLongPtrW(h, GWLP_USERDATA,
                          reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return TRUE;
    }
    auto* self = reinterpret_cast<Window*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (self) return self->handleMessage(h, m, w, l);
    return DefWindowProcW(h, m, w, l);
}

LRESULT Window::handleMessage(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (ImGui::GetCurrentContext() != nullptr && ImGui_ImplWin32_WndProcHandler(h, m, w, l)) {
        return TRUE;
    }
    switch (m) {
    case WM_SIZE: {
        std::uint32_t nw = LOWORD(l), nh = HIWORD(l);
        if (nw > 0 && nh > 0 && (nw != m_width || nh != m_height)) {
            m_width = nw; m_height = nh;
            if (m_onResize) m_onResize(nw, nh);
        }
        return 0;
    }
    case WM_CLOSE:
        m_shouldExit = true;
        return 0;
    case WM_ACTIVATE:
    case WM_SHOWWINDOW:
    case WM_SETTINGCHANGE:
        // DWM discards caption attributes that were set before it composed the
        // frame, and drops them again when the system theme changes.
        if (!m_captionThemed || m == WM_SETTINGCHANGE) {
            m_captionThemed = true;
            if (m_log != nullptr) {
                applyDarkCaption(h, *m_log);
            }
        }
        return DefWindowProcW(h, m, w, l);
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(h, m, w, l);
    }
}

} // namespace krk::platform
