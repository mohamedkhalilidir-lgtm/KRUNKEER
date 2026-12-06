#include "features/overlay/OverlayHost.h"
#include "features/overlay/OverlayLayout.h"
#include "core/Logger.h"
#include "ui/Theme.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>

namespace krk::features::overlay {

OverlayHost::OverlayHost(core::App& app,
                         platform::Window& win,
                         render::D3D11Device& dev,
                         render::ImGuiLayer& imgui)
    : m_app(app), m_win(win), m_dev(dev), m_imgui(imgui) {}

OverlayHost::~OverlayHost() {
    shutdown();
}

core::Status OverlayHost::initialize() {
    if (m_initialized) {
        return core::Status(core::ErrorCode::AlreadyInitialized,
                            "OverlayHost already initialized");
    }

    m_sys.init(m_app.logger());

    if (!m_loader.start()) {
        m_app.logger().warn("Synthetic data provider could not start.");
    }
    (void)m_loader.update(m_dtSeconds,
                          Vec2{ static_cast<float>(m_win.width()),
                                static_cast<float>(m_win.height()) });

    // Seed the smoothed cursor so frame 1's aim trace does not draw a giant
    // diagonal from the corner of the screen.
    m_input.BeginFrame(m_win.hwnd());
    m_smoothedCursor = Vec2{ m_input.MouseX(), m_input.MouseY() };
    m_input.EndFrame();

    m_router.setCallback([this](platform::Action a) { handleHotkey(a); });
    m_router.applyBindings(m_app.config().active().hot);

    m_initialized = true;
    m_app.logger().info("OverlayHost initialized");
    return core::Status::ok();
}

void OverlayHost::shutdown() noexcept {
    if (!m_initialized) return;
    m_loader.stop();
    m_sys.shutdown();
    m_initialized = false;
    m_app.logger().info("OverlayHost shutdown");
}

void OverlayHost::handleHotkey(platform::Action a) {
    switch (a) {
    case platform::Action::ToggleOverlay: m_t.esp   = !m_t.esp;
                                          m_t.aim   = !m_t.aim;
                                          m_t.radar = !m_t.radar;
                                          break;
    case platform::Action::ToggleEsp:     m_t.esp   = !m_t.esp; break;
    case platform::Action::ToggleAim:     m_t.aim   = !m_t.aim; break;
    case platform::Action::ToggleRadar:   m_t.radar = !m_t.radar; break;
    case platform::Action::ToggleUi:      m_t.ui    = !m_t.ui;    break;
    case platform::Action::ExitApp:       m_win.requestExit(); break;
    }
}

void OverlayHost::onFrame() {
    if (!m_initialized) return;

    m_app.beginFrame();
    m_input.BeginFrame(m_win.hwnd());
    m_router.tick(m_input);

    // FPS shaping — feed advances with stable dt.
    const float dt = m_dtSeconds;
    (void)m_loader.update(dt, Vec2{ static_cast<float>(m_win.width()),
                                    static_cast<float>(m_win.height()) });
    auto& profile = m_app.config().mutableActive();

    // ImGui frame.
    m_imgui.beginFrame(m_win.width(), m_win.height());
    ui::applyDark(profile.ui.windowBg);
    ImGui::GetIO().FontGlobalScale = profile.ui.uiScale;

    // Live overlay first: it targets the foreground draw list, so the
    // settings shell below always paints on top of it.
    drawOverlay();

    if (m_t.ui) {
        drawPremiumShell();
    }

    m_imgui.render();
    m_dev.beginFrame();
    m_imgui.endFrame();
    m_dev.endFrame();

    m_input.EndFrame();
    m_app.endFrame();
}

void OverlayHost::drawOverlay() {
    auto& profile = m_app.config().mutableActive();
    const Vec2 viewport{ static_cast<float>(m_win.width()),
                         static_cast<float>(m_win.height()) };

    data::MockGameFeed feed;
    feed.setSnapshot(m_loader.frame().players,
                     m_loader.frame().frame,
                     m_loader.frame().viewport);
    if (feed.players().empty()) return;

    // Camera is derived from the synthetic local player, mirroring what a
    // real provider would hand over.
    const data::Player& local = feed.localPlayer();
    esp::CameraState camera{};
    camera.pos      = local.origin;
    camera.yawRad   = local.yawRad;
    camera.pitchRad = local.pitchRad;
    if (viewport.x > 0.0f && viewport.y > 0.0f) {
        camera.aspect = viewport.x / viewport.y;
    }

    const Vec2 cursor{ m_input.MouseX(), m_input.MouseY() };

    if (m_t.esp && profile.esp.enabled) {
        const esp::EspFrame frame = esp::build(feed, camera, profile.esp, viewport);
        esp::render(frame, profile.esp);
    }

    if (m_t.aim && profile.aim.enabled) {
        const std::optional<aim::Target> target =
            aim::pickTarget(feed, camera, profile.aim, cursor);
        // Demonstrate the smoothing curve: converge on the picked target,
        // fall back to the real cursor when nothing is in range.
        const Vec2 goal = target ? target->screenPos : cursor;
        m_smoothedCursor = aim::smoothed(m_smoothedCursor, goal,
                                         profile.aim.smoothing, m_dtSeconds);
        if (profile.aim.showFovCircle) {
            aim::renderFovCircle(profile.aim, cursor);
        }
        aim::renderAimTrace(target, cursor, m_smoothedCursor);
    }

    if (m_t.radar && profile.radar.enabled) {
        radar::render(feed, camera, profile.radar);
    }
}

void OverlayHost::drawSettingsControls() {
    auto& p = m_app.config().mutableActive();
    ImGui::Checkbox("ESP enabled", &p.esp.enabled); ImGui::Checkbox("Boxes", &p.esp.box); ImGui::Checkbox("Skeleton", &p.esp.skeleton);
    ImGui::Checkbox("Names", &p.esp.names); ImGui::Checkbox("Health", &p.esp.healthBar); ImGui::Checkbox("Distance", &p.esp.showDist);
    ImGui::SliderFloat("Max distance", &p.esp.maxDistance, 5, 500);
    ImGui::Separator(); ImGui::Checkbox("Aim visualization", &p.aim.enabled); ImGui::Checkbox("FOV circle", &p.aim.showFovCircle);
    ImGui::SliderFloat("FOV radius", &p.aim.fovPixels, 10, 600); ImGui::SliderFloat("Smoothing", &p.aim.smoothing, .1f, 60);
    ImGui::Separator(); ImGui::Checkbox("Radar enabled", &p.radar.enabled); ImGui::Checkbox("Rotate radar", &p.radar.rotateWithCamera);
    ImGui::SliderFloat("Radar range", &p.radar.range, 5, 300); ImGui::SliderFloat("Radar size", &p.radar.radiusPx, 32, 320);
}

void OverlayHost::drawPremiumShell() {
    static constexpr const char* pages[] = { "Dashboard", "Visual Lab", "Entity Simulator", "Radar Preview", "Data Sources", "Profiles", "Settings" };
    static constexpr const char* descriptions[] = { "System overview", "Synthetic visual controls", "Explore synthetic entities", "Contained radar preview", "Provider health and validation", "Manage local profiles", "Application preferences" };
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const auto& status = m_loader.status();
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(display);
    ImGui::Begin("KRUNKEER Application", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);

    const float sidebarWidth = std::clamp(display.x * 0.19f, 190.0f, 250.0f);
    ImGui::BeginChild("Sidebar", ImVec2(sidebarWidth, 0), ImGuiChildFlags_Borders);
    ImGui::TextColored(ImVec4(.94f, .39f, .21f, 1), "KRUNKEER");
    ImGui::TextDisabled("SYNTHETIC STUDIO");
    ImGui::Separator();
    for (int i = 0; i < 7; ++i) if (ImGui::Selectable(pages[i], m_page == i, 0, ImVec2(0, 34))) m_page = i;
    ImGui::SetCursorPosY(std::max(ImGui::GetCursorPosY(), ImGui::GetWindowHeight() - 62.0f));
    ImGui::Separator();
    ImGui::TextDisabled("Standalone build");
    ImGui::TextDisabled("Synthetic provider only");
    ImGui::EndChild();
    ImGui::SameLine(0.0f, 12.0f);

    ImGui::BeginChild("Workspace", ImVec2(0, 0), ImGuiChildFlags_None);
    ImGui::BeginChild("Header", ImVec2(0, 70), ImGuiChildFlags_Borders);
    ImGui::Text("%s", pages[m_page]);
    ImGui::TextDisabled("%s", descriptions[m_page]);
    ImGui::SameLine(std::max(180.0f, ImGui::GetWindowWidth() - 230.0f));
    ImGui::TextColored(ImVec4(.94f, .39f, .21f, 1), "%s", status.running ? "SYNTHETIC ONLINE" : "SYNTHETIC OFFLINE");
    ImGui::SameLine(); ImGui::TextDisabled("v0.2.0");
    ImGui::EndChild();
    ImGui::Spacing();
    ImGui::BeginChild("PageContent", ImVec2(0, -44), ImGuiChildFlags_None);
    auto beginCard = [](const char* title, float height = 0.0f) { ImGui::BeginChild(title, ImVec2(0, height), ImGuiChildFlags_Borders); ImGui::Text("%s", title); ImGui::Separator(); };
    auto endCard = [] { ImGui::EndChild(); };
    auto& profile = m_app.config().mutableActive();

    if (m_page == 4) {
        beginCard("Data provider");
        ImGui::Text("Provider: %s", status.provider.c_str());
        ImGui::Text("Connection: %s", status.running ? "Running" : "Stopped");
        ImGui::Text("Source classification: Synthetic data");
        ImGui::Text("Update frequency: %.1f Hz", status.updatesPerSecond);
        ImGui::Text("Records received: %zu", status.records);
        ImGui::Text("Validation errors: %zu", status.validationErrors);
        if (status.lastUpdate.time_since_epoch().count() != 0) {
            const auto age = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - status.lastUpdate).count();
            ImGui::Text("Last successful update: %lld sec ago", static_cast<long long>(std::max<std::int64_t>(0, age)));
        } else ImGui::TextDisabled("Last successful update: never");
        if (ImGui::Button(status.running ? "Stop provider" : "Start provider")) { if (status.running) m_loader.stop(); else (void)m_loader.start(); }
        if (!status.error.empty()) ImGui::TextColored(ImVec4(1, .35f, .25f, 1), "%s", status.error.c_str());
        endCard();
    } else if (m_page == 1) {
        beginCard("Visual controls", 390.0f); drawSettingsControls(); endCard();
        ImGui::Spacing(); beginCard("Synthetic ESP preview");
        ImGui::TextDisabled("Entity markers reflect the current synthetic snapshot");
        const ImVec2 previewMin = ImGui::GetCursorScreenPos();
        const ImVec2 previewSize{ ImGui::GetContentRegionAvail().x, std::max(150.0f, ImGui::GetContentRegionAvail().y - 8.0f) };
        if (isDrawableCanvas(previewSize.x, previewSize.y)) ImGui::InvisibleButton("EspPreviewCanvas", previewSize);
        ImDrawList* draw = ImGui::GetWindowDrawList();
        draw->PushClipRect(previewMin, ImVec2(previewMin.x + previewSize.x, previewMin.y + previewSize.y), true);
        draw->AddRectFilled(previewMin, ImVec2(previewMin.x + previewSize.x, previewMin.y + previewSize.y), IM_COL32(9, 12, 17, 255), 6.0f);
        const auto& players = m_loader.frame().players;
        const float centerY = previewMin.y + previewSize.y * .52f;
        const float fovRadius = previewFovRadius(profile.aim.fovPixels, previewSize.x, previewSize.y);
        if (profile.aim.showFovCircle) draw->AddCircle(ImVec2(previewMin.x + previewSize.x * .5f, centerY), fovRadius, IM_COL32(240, 162, 55, 190), 48, 1.3f);
        for (std::size_t i = 0; i < players.size(); ++i) {
            if (players[i].isLocal || !profile.esp.enabled) continue;
            const float x = previewMin.x + previewSize.x * (.22f + .56f * static_cast<float>((i * 37u) % 100u) / 100.0f);
            const float h = std::clamp(previewSize.y * (.44f - players[i].distanceFromLocal * .0005f), 35.0f, previewSize.y * .65f);
            const ImVec2 topLeft{x - 13.0f, centerY - h * .5f};
            const ImVec2 bottomRight{x + 13.0f, centerY + h * .5f};
            const ImU32 color = players[i].isFriend ? IM_COL32(81, 190, 142, 255) : IM_COL32(240, 100, 53, 255);
            if (profile.esp.box) draw->AddRect(topLeft, bottomRight, color, 1.0f, 0, 1.5f);
            if (profile.esp.skeleton) {
                draw->AddLine(ImVec2(x, topLeft.y + h * .18f), ImVec2(x, centerY), color, 1.2f);
                draw->AddLine(ImVec2(x, centerY), ImVec2(x - 9.0f, bottomRight.y - h * .16f), color, 1.2f);
                draw->AddLine(ImVec2(x, centerY), ImVec2(x + 9.0f, bottomRight.y - h * .16f), color, 1.2f);
            }
            if (profile.esp.healthBar) {
                draw->AddRectFilled(ImVec2(x - 18.0f, bottomRight.y - h * std::clamp(players[i].health01, 0.0f, 1.0f)), ImVec2(x - 15.0f, bottomRight.y), IM_COL32(81, 190, 142, 255));
            }
            if (profile.esp.names) draw->AddText(ImVec2(x - 22.0f, topLeft.y - 17.0f), IM_COL32(242, 243, 245, 255), players[i].name.c_str());
            if (profile.esp.showDist) {
                char distance[32]{};
                std::snprintf(distance, sizeof(distance), "%.0fm", players[i].distanceFromLocal);
                draw->AddText(ImVec2(x - 12.0f, bottomRight.y + 3.0f), IM_COL32(150, 157, 169, 255), distance);
            }
        }
        draw->PopClipRect();
        endCard();
    } else if (m_page == 2) {
        beginCard("Entity simulator");
        ImGui::Text("Synthetic entities: %zu", status.records);
        ImGui::Checkbox("ESP overlay", &m_t.esp); ImGui::Checkbox("Aim visualization", &m_t.aim); ImGui::Checkbox("Radar", &m_t.radar);
        for (const auto& entity : m_loader.frame().players) ImGui::BulletText("%s  |  %.0f m  |  %s", entity.name.c_str(), entity.distanceFromLocal, entity.isFriend ? "Friend" : "Entity");
        endCard();
    } else if (m_page == 3) {
        beginCard("Radar preview");
        ImGui::TextDisabled("Contained preview from the normalized synthetic snapshot");
        ImGui::Checkbox("Show radar", &m_t.radar);
        const ImVec2 canvasMin = ImGui::GetCursorScreenPos();
        const ImVec2 canvasSize{ ImGui::GetContentRegionAvail().x, std::max(220.0f, ImGui::GetContentRegionAvail().y - 8.0f) };
        if (isDrawableCanvas(canvasSize.x, canvasSize.y)) ImGui::InvisibleButton("RadarCanvas", canvasSize);
        auto preview = profile.radar;
        preview.enabled = m_t.radar;
        preview.radiusPx = std::clamp(std::min(canvasSize.x, canvasSize.y) * .38f, 60.0f, 180.0f);
        preview.posPixels = { canvasMin.x + canvasSize.x * .5f, canvasMin.y + canvasSize.y * .5f };
        data::MockGameFeed radarFeed;
        radarFeed.setSnapshot(m_loader.frame().players, m_loader.frame().frame, m_loader.frame().viewport);
        esp::CameraState camera{};
        const auto& framePlayers = m_loader.frame().players;
        const auto local = std::find_if(framePlayers.begin(), framePlayers.end(), [](const auto& q) { return q.isLocal; });
        if (local != framePlayers.end()) { camera.pos = local->origin; camera.yawRad = local->yawRad; }
        // Draw into the window list so the clip rect below actually applies.
        ImDrawList* draw = ImGui::GetWindowDrawList();
        draw->PushClipRect(canvasMin, ImVec2(canvasMin.x + canvasSize.x, canvasMin.y + canvasSize.y), true);
        radar::render(radarFeed, camera, preview, draw);
        draw->PopClipRect();
        endCard();
    } else if (m_page == 5) {
        beginCard("Profiles");
        static char nameBuf[64] = "default"; ImGui::InputText("Profile name", nameBuf, sizeof(nameBuf));
        if (ImGui::Button("Save profile")) {
            profile.name = nameBuf;
            const core::Status saved = m_app.config().save(profile, nameBuf);
            if (saved) m_app.setActiveProfileName(nameBuf);
            else m_app.logger().warn("Profile save failed: " + saved.error().message);
        }
        ImGui::SameLine();
        if (ImGui::Button("Reload profile")) {
            const core::Status reloaded = m_app.config().reloadActive(nameBuf);
            if (reloaded) m_app.setActiveProfileName(nameBuf);
            else m_app.logger().warn("Profile reload failed: " + reloaded.error().message);
        }
        endCard();
    } else if (m_page == 6) {
        beginCard("Settings");
        ImGui::Checkbox("Show performance summary", &profile.ui.showProfiler);
        ImGui::SliderFloat("UI scale", &profile.ui.uiScale, .75f, 1.5f);
        ImGui::Checkbox("Vertical sync", &profile.app.vsync);
        endCard();
    } else {
        beginCard("Overview");
        ImGui::TextWrapped("A standalone visual sandbox powered by a synthetic provider.");
        ImGui::Text("Active provider: %s", status.provider.c_str()); ImGui::Text("Synthetic records: %zu", status.records);
        ImGui::Text("Pipeline: provider  >  validation  >  normalized snapshot  >  renderer");
        if (profile.ui.showProfiler) ImGui::Text("Performance: %.1f FPS  |  %.2f ms/frame", m_app.frames().Fps(), m_app.frames().AverageFrameMs());
        endCard();
    }
    ImGui::EndChild();
    ImGui::Separator();
    ImGui::Text("%.1f FPS  |  %.2f ms  |  Data: %s", m_app.frames().Fps(), m_app.frames().AverageFrameMs(), status.running ? "Synthetic online" : "Stopped");
    ImGui::EndChild();
    ImGui::End();
}

} // namespace krk::features::overlay
