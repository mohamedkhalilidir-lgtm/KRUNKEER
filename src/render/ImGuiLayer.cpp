#include "render/ImGuiLayer.h"
#include "ui/Theme.h"

#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_dx11.h>

namespace krk::render {

bool ImGuiLayer::initialize(HWND hwnd, D3D11Device& dev) noexcept {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.DeltaTime = 1.0f / 60.0f;

    // Type first: the atlas is built on the first frame, so faces must be
    // registered before the backend creates the font texture.
    ui::loadFonts();

    // Style is set by ui::Theme.
    if (!ImGui_ImplWin32_Init(hwnd)) {
        ImGui::DestroyContext();
        return false;
    }
    if (!ImGui_ImplDX11_Init(dev.device(), dev.context())) {
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        return false;
    }
    m_initialized = true;
    return true;
}

void ImGuiLayer::shutdown() noexcept {
    if (!m_initialized) return;
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    m_initialized = false;
}

void ImGuiLayer::beginFrame(std::uint32_t width, std::uint32_t height) noexcept {
    if (!m_initialized) return;
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();

    // DisplaySize must be final before NewFrame(): the main viewport, layout
    // and DPI scaling are all resolved from it at that point.
    ImGuiIO& io = ImGui::GetIO();
    if (width > 0 && height > 0) {
        io.DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));
    }

    ImGui::NewFrame();
}

void ImGuiLayer::render() noexcept {
    if (!m_initialized) return;
    ImGui::Render();
}

void ImGuiLayer::endFrame() noexcept {
    if (!m_initialized) return;
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
}

void ImGuiLayer::onDeviceChanged() noexcept {
    if (!m_initialized) return;
    ImGui_ImplDX11_InvalidateDeviceObjects();
    ImGui_ImplDX11_CreateDeviceObjects();
}

void ImGuiLayer::addInputCharacter(unsigned int c) noexcept {
    if (!m_initialized) return;
    ImGuiIO& io = ImGui::GetIO();
    io.AddInputCharacter(c);
}

} // namespace krk::render
