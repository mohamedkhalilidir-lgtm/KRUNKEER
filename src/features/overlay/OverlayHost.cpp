#include "features/overlay/OverlayHost.h"
#include "features/overlay/OverlayLayout.h"
#include "core/Logger.h"
#include "ui/Theme.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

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
    // F1 and INSERT both drive the shell. The per-pass panics stay on F2/F3/F4
    // so nothing that used to be one keypress away moved further away.
    case platform::Action::ToggleOverlay: m_t.ui    = !m_t.ui;    break;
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
    ui::applyDark(profile.ui.windowBg, profile.ui.uiScale);

    // Live pass: the background list when the shell is up, otherwise the
    // foreground list so HUD graphics stay on top of the game.
    ImDrawList* live = m_t.ui ? ImGui::GetBackgroundDrawList() : nullptr;
    drawOverlay(live);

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

void OverlayHost::drawOverlay(ImDrawList* dl) {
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
        esp::render(frame, profile.esp, dl);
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
            aim::renderFovCircle(profile.aim, cursor, dl);
        }
        aim::renderAimTrace(target, cursor, m_smoothedCursor, dl);
    }

    if (m_t.radar && profile.radar.enabled) {
        radar::render(feed, camera, profile.radar, dl);
    }
}

void OverlayHost::drawSettingsControls(int group) {
    auto& p = m_app.config().mutableActive();
    if (group == 0) {
        ui::toggleRow("Enabled", &p.esp.enabled);
        ui::toggleRow("Corner boxes", &p.esp.box);
        ui::toggleRow("Skeleton", &p.esp.skeleton);
        ui::toggleRow("Names", &p.esp.names);
        ui::toggleRow("Health bars", &p.esp.healthBar);
        ui::toggleRow("Distance labels", &p.esp.showDist);
        ImGui::Dummy(ImVec2(0.0f, ui::sp(6.0f)));
        ui::sliderRow("Render distance", &p.esp.maxDistance, 5, 500, "%.0f m");
    } else if (group == 1) {
        ui::toggleRow("Aim visualization", &p.aim.enabled);
        ui::toggleRow("FOV circle", &p.aim.showFovCircle);
        ImGui::Dummy(ImVec2(0.0f, ui::sp(6.0f)));
        ui::sliderRow("FOV radius", &p.aim.fovPixels, 10, 600, "%.0f px");
        ui::sliderRow("Smoothing", &p.aim.smoothing, .1f, 60, "%.1f");
    } else {
        ui::toggleRow("Radar", &p.radar.enabled);
        ui::toggleRow("Rotate with camera", &p.radar.rotateWithCamera);
        ImGui::Dummy(ImVec2(0.0f, ui::sp(6.0f)));
        ui::sliderRow("Range", &p.radar.range, 5, 300, "%.0f m");
        ui::sliderRow("Size", &p.radar.radiusPx, 32, 320, "%.0f px");
    }
}

// ---------------------------------------------------------------------------
// Shell
//
// Same composition as the standalone loader: a titled surface on the left, a
// status header over the workspace, flat cards on an oxblood wash, gold only
// where something is actually live. Colours and metrics come from ui/Theme.h
// so the two shells cannot drift apart.
// ---------------------------------------------------------------------------

namespace {

const char* const kPages[] = {
    "Dashboard", "Visual Lab", "Entity Simulator", "Radar Preview",
    "Data Sources", "Profiles", "Settings",
};
const int kPageCount = static_cast<int>(sizeof(kPages) / sizeof(kPages[0]));

const char* const kPageDescriptions[] = {
    "System overview",
    "Synthetic visual controls",
    "Explore synthetic entities",
    "Contained radar preview",
    "Provider health and validation",
    "Manage local profiles",
    "Application preferences",
};

// Sub-views that genuinely exist inside a page. Empty means "no tab row".
const char* const kDashTabs[] = { "Overview", "Entities" };
const char* const kLabTabs[]  = { "ESP", "Aim", "Radar" };

int tabsForPage(int page, const char* const** labels) {
    switch (page) {
    case 0: *labels = kDashTabs; return 2;
    case 1: *labels = kLabTabs;  return 3;
    default: *labels = nullptr;  return 0;
    }
}

// Case-insensitive substring test for the sidebar filter.
bool contains(const char* haystack, const char* needle) {
    if (needle == nullptr || *needle == '\0') return true;
    if (haystack == nullptr) return false;
    const std::size_t n = std::strlen(needle);
    for (const char* p = haystack; *p; ++p) {
        std::size_t i = 0;
        while (i < n && p[i] != '\0' && std::tolower(static_cast<unsigned char>(p[i])) ==
                                       std::tolower(static_cast<unsigned char>(needle[i]))) {
            ++i;
        }
        if (i == n) return true;
    }
    return false;
}

} // namespace

void OverlayHost::drawPremiumShell() {
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const auto& status = m_loader.status();
    const ui::Palette& pal = ui::palette();
    auto& profile = m_app.config().mutableActive();

    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(display);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::Begin("KRUNKEER Application", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove |
                 ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings |
                 ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar |
                 ImGuiWindowFlags_NoScrollWithMouse);

    const ImVec2 origin = ImGui::GetWindowPos();
    ImDrawList* bg = ImGui::GetWindowDrawList();

    // Wine wash with a warm bloom across the top third.
    bg->AddRectFilledMultiColor(origin, ImVec2(origin.x + display.x, origin.y + display.y),
                                pal.bgTop, pal.bgTop, pal.bgBot, pal.bgBot);
    bg->AddRectFilledMultiColor(origin, ImVec2(origin.x + display.x, origin.y + display.y * 0.45f),
                                ui::rgba(198, 141, 47, 15), ui::rgba(198, 141, 47, 15),
                                ui::rgba(198, 141, 47, 0), ui::rgba(198, 141, 47, 0));

    const float margin = ui::sp(16.0f);
    const float sidebarW = ui::sidebarWidth(display.x);
    const float bodyH = display.y - margin * 2.0f;

    // ------------------------------------------------------------------ sidebar
    ImGui::SetCursorPos(ImVec2(margin, margin));
    ui::beginSurface("##sidebar", ImVec2(sidebarW, bodyH), 13.0f);
    {
        const float markSize = ui::sp(32.0f);
        const ImVec2 headPos = ImGui::GetCursorScreenPos();
        ui::mark(ImGui::GetWindowDrawList(),
                 ImVec2(headPos.x, headPos.y + ui::sp(2.0f)), markSize);

        ImGui::Dummy(ImVec2(markSize, markSize));
        ImGui::SameLine(0.0f, ui::sp(10.0f));
        ImGui::BeginGroup();
        ImGui::PushFont(ui::semiFont(), 18.0f);
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(pal.gold), "KRUNKER");
        ImGui::PopFont();
        ui::sectionLabel("SYNTHETIC STUDIO", 1.2f);
        ImGui::EndGroup();

        // Version chip sits on the header row, hard against the card edge.
        const float chipW = ui::chipWidth("v0.2.0");
        ImGui::SetCursorScreenPos(ImVec2(headPos.x + sidebarW - chipW - ui::sp(28.0f),
                                         headPos.y + ui::sp(6.0f)));
        ui::chip("v0.2.0");

        ImGui::SetCursorScreenPos(ImVec2(headPos.x, headPos.y + markSize + ui::sp(14.0f)));
        ImGui::PushStyleColor(ImGuiCol_Separator, ImGui::ColorConvertU32ToFloat4(pal.border));
        ImGui::Separator();
        ImGui::PopStyleColor();
        ImGui::Dummy(ImVec2(0.0f, ui::sp(10.0f)));

        ui::searchBox(m_navFilter, static_cast<int>(sizeof(m_navFilter)), "Search...");

        ImGui::Dummy(ImVec2(0.0f, ui::sp(8.0f)));
        ui::sectionLabel("NAVIGATION");
        ImGui::Dummy(ImVec2(0.0f, ui::sp(4.0f)));

        for (int i = 0; i < kPageCount; ++i) {
            if (!contains(kPages[i], m_navFilter)) continue;
            if (ui::navGlyph(i, kPages[i], m_page == i)) {
                m_app.logger().info("nav: press " + std::to_string(i));
                m_page = i;
            }
        }

        // Provider block, pinned to the card's foot.
        const float footerH = ui::sp(128.0f);
        ImGui::SetCursorPos(ImVec2(ImGui::GetStyle().WindowPadding.x,
                                   ImGui::GetWindowHeight() - footerH));
        ImGui::PushStyleColor(ImGuiCol_Separator, ImGui::ColorConvertU32ToFloat4(pal.border));
        ImGui::Separator();
        ImGui::PopStyleColor();
        ImGui::Dummy(ImVec2(0.0f, ui::sp(12.0f)));

        ui::pill(status.running ? "PROVIDER ONLINE" : "PROVIDER OFFLINE", status.running);

        ImGui::Dummy(ImVec2(0.0f, ui::sp(14.0f)));
        ImGui::PushFont(ui::semiFont(), ui::sp(11.0f));
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(pal.textSoft), "KRUNKER");
        ImGui::PopFont();
        ui::sectionLabel("INSERT / F1 - MENU", 1.1f);
    }
    ui::endSurface();

    // ------------------------------------------------------------------ workspace
    ImGui::SameLine(0.0f, ui::sp(12.0f));
    ImGui::BeginChild("##workspace", ImVec2(0.0f, bodyH), ImGuiChildFlags_None);
    {
        const char* pillText = status.running ? "PROVIDER ONLINE" : "PROVIDER OFFLINE";
        const float pillW = ui::pillWidth(pillText);

        // Header: page title, description, sub-tabs, live status.
        const char* const* headTabs = nullptr;
        const int headTabCount = tabsForPage(m_page, &headTabs);
        const float headerH = headTabCount > 0 ? ui::sp(104.0f) : ui::sp(86.0f);
        ui::beginSurface("##header", ImVec2(0.0f, headerH), 13.0f);
        {
            const ImVec2 hp = ImGui::GetCursorScreenPos();
            const float availW = ImGui::GetContentRegionAvail().x;
            ImDrawList* dl = ImGui::GetWindowDrawList();

            dl->AddText(ui::semiFont(), ui::sp(21.0f),
                        ImVec2(hp.x, hp.y + ui::sp(1.0f)), pal.text, kPages[m_page]);
            dl->AddText(ui::bodyFont(), ui::sp(12.5f),
                        ImVec2(hp.x, hp.y + ui::sp(30.0f)), pal.dim,
                        kPageDescriptions[m_page]);

            ImGui::SetCursorScreenPos(ImVec2(hp.x + availW - pillW, hp.y + ui::sp(12.0f)));
            ui::pill(pillText, status.running);

            char pageNo[32];
            std::snprintf(pageNo, sizeof(pageNo), "PAGE %02d / %02d",
                          m_page + 1, kPageCount);
            const float pnW = ui::trackedWidth(ui::semiFont(), ui::sp(9.5f), pageNo, ui::sp(1.4f));
            ui::trackedText(dl, ui::semiFont(), ui::sp(9.5f),
                            ImVec2(hp.x + availW - pnW,
                                   hp.y + (headTabCount > 0 ? ui::sp(67.0f) : ui::sp(50.0f))),
                            ui::withAlpha(pal.dim, 190), pageNo, ui::sp(1.4f));

            // Sub-views, when the page has them. The hairline anchors the row
            // to the title block the way the reference screen does.
            if (headTabCount > 0) {
                dl->AddLine(ImVec2(hp.x, hp.y + ui::sp(58.0f)),
                            ImVec2(hp.x + availW, hp.y + ui::sp(58.0f)), pal.border, 1.0f);

                ImGui::SetCursorScreenPos(ImVec2(hp.x, hp.y + ui::sp(62.0f)));
                for (int i = 0; i < headTabCount; ++i) {
                    if (i > 0) ImGui::SameLine(0.0f, ui::sp(18.0f));
                    if (ui::tab(headTabs[i], m_subTab[m_page] == i)) m_subTab[m_page] = i;
                }
            }
        }
        ui::endSurface();

        ImGui::Dummy(ImVec2(0.0f, ui::sp(10.0f)));

        const float footH = ui::sp(34.0f);
        ImGui::BeginChild("##page", ImVec2(0.0f, -footH), ImGuiChildFlags_None);
        {
            if (m_page == 4) {
                // ---------------------------------------------- data sources
                const float gap = ui::sp(10.0f);
                const float pageH = ImGui::GetWindowHeight()
                    - ImGui::GetCursorPosY() - ImGui::GetStyle().WindowPadding.y;
                const float contentW = ImGui::GetContentRegionAvail().x;
                const float leftW = std::floor((contentW - gap) * 0.58f);

                ui::beginCard("Data provider", "DATA PROVIDER", ImVec2(leftW, pageH),
                              status.running ? "LIVE" : "IDLE");
                ui::fieldRow("Provider", status.provider.c_str());
                ui::fieldRow("Connection", status.running ? "Running" : "Stopped");
                ui::fieldRow("Classification", "Synthetic data");
                {
                    char hz[32];
                    std::snprintf(hz, sizeof(hz), "%.1f Hz", status.updatesPerSecond);
                    ui::fieldRow("Update frequency", hz);
                }
                {
                    char rec[32];
                    std::snprintf(rec, sizeof(rec), "%zu", status.records);
                    ui::fieldRow("Records received", rec);
                }
                {
                    char bad[32];
                    std::snprintf(bad, sizeof(bad), "%zu", status.validationErrors);
                    ui::fieldRow("Validation errors", bad);
                }
                if (status.lastUpdate.time_since_epoch().count() != 0) {
                    const auto age = std::chrono::duration_cast<std::chrono::seconds>(
                        std::chrono::steady_clock::now() - status.lastUpdate).count();
                    char last[48];
                    std::snprintf(last, sizeof(last), "%lld sec ago",
                                  static_cast<long long>(std::max<std::int64_t>(0, age)));
                    ui::fieldRow("Last update", last);
                } else {
                    ui::fieldRow("Last update", "never");
                }

                ImGui::Dummy(ImVec2(0.0f, ui::sp(14.0f)));
                if (status.running) {
                    if (ui::ghostButton("Stop provider", ImVec2(ui::sp(160.0f), ui::sp(38.0f)))) {
                        m_loader.stop();
                    }
                } else {
                    if (ui::primaryButton("Start provider", ImVec2(ui::sp(160.0f), ui::sp(38.0f)))) {
                        (void)m_loader.start();
                    }
                }
                if (!status.error.empty()) {
                    ImGui::Dummy(ImVec2(0.0f, ui::sp(10.0f)));
                    ImGui::PushFont(ui::bodyFont(), 11.5f);
                    ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(pal.err), "%s",
                                       status.error.c_str());
                    ImGui::PopFont();
                }

                ImGui::Dummy(ImVec2(0.0f, ui::sp(16.0f)));
                ImGui::PushStyleColor(ImGuiCol_Separator, ImGui::ColorConvertU32ToFloat4(pal.border));
                ImGui::Separator();
                ImGui::PopStyleColor();
                ImGui::Dummy(ImVec2(0.0f, ui::sp(10.0f)));
                ui::sectionLabel("LAST FRAME");
                ImGui::Dummy(ImVec2(0.0f, ui::sp(4.0f)));
                {
                    const auto& frame = m_loader.frame();
                    char idx[32];
                    std::snprintf(idx, sizeof(idx), "%u", frame.frame);
                    ui::fieldRow("Frame index", idx);
                    char vp[48];
                    std::snprintf(vp, sizeof(vp), "%.0f x %.0f",
                                  frame.viewport.x, frame.viewport.y);
                    ui::fieldRow("Viewport", vp);
                    char pc[32];
                    std::snprintf(pc, sizeof(pc), "%zu", frame.players.size());
                    ui::fieldRow("Players", pc);
                }
                ui::endCard();

                ImGui::SameLine(0.0f, gap);
                ui::beginCard("Ingest", "INGEST STAGES", ImVec2(0.0f, pageH), "SYNTHETIC");
                {
                    const char* const stages[] = {
                        "Provider", "Schema check", "Snapshot", "Renderer",
                    };
                    const char* const notes[] = {
                        "synthetic feed", status.validationErrors == 0 ? "clean" : "rejected rows",
                        "immutable copy", "drawn each frame",
                    };
                    for (int i = 0; i < 4; ++i) {
                        const ImVec2 row = ImGui::GetCursorScreenPos();
                        const float rowH = ui::sp(38.0f);
                        ImGui::Dummy(ImVec2(ImGui::GetContentRegionAvail().x, rowH));
                        ImDrawList* dl = ImGui::GetWindowDrawList();
                        const float dotX = row.x + ui::sp(5.0f);
                        const float dotY = row.y + rowH * 0.5f;
                        if (i + 1 < 4) {
                            dl->AddLine(ImVec2(dotX, dotY + ui::sp(6.0f)),
                                        ImVec2(dotX, dotY + rowH - ui::sp(6.0f)),
                                        pal.border, 1.0f);
                        }
                        const bool live = status.running && i == 0;
                        dl->AddCircleFilled(ImVec2(dotX, dotY), ui::sp(2.8f),
                                            live ? pal.gold : pal.borderHi);
                        ui::trackedText(dl, ui::semiFont(), ui::sp(10.0f),
                                        ImVec2(row.x + ui::sp(18.0f), dotY - ui::sp(5.0f)),
                                        pal.textSoft, stages[i], ui::sp(1.2f));
                        const float nw = ui::trackedWidth(ui::semiFont(), ui::sp(9.5f),
                                                          notes[i], ui::sp(1.0f));
                        ui::trackedText(dl, ui::semiFont(), ui::sp(9.5f),
                                        ImVec2(row.x + ImGui::GetContentRegionAvail().x - nw,
                                               dotY - ui::sp(4.5f)),
                                        ui::withAlpha(pal.dim, 170), notes[i], ui::sp(1.0f));
                    }

                    ImGui::Dummy(ImVec2(0.0f, ui::sp(10.0f)));
                    ui::sectionLabel("GUARANTEES");
                    ImGui::Dummy(ImVec2(0.0f, ui::sp(4.0f)));
                    const char* const guarantees[] = {
                        "No process is read",
                        "No network calls",
                        "Frames generated locally",
                        "Failures never crash the host",
                    };
                    for (const char* line : guarantees) {
                        const ImVec2 row = ImGui::GetCursorScreenPos();
                        ImGui::Dummy(ImVec2(ImGui::GetContentRegionAvail().x, ui::sp(20.0f)));
                        ImGui::GetWindowDrawList()->AddCircleFilled(
                            ImVec2(row.x + ui::sp(3.0f), row.y + ui::sp(10.0f)),
                            ui::sp(2.2f), pal.goldDeep);
                        ImGui::GetWindowDrawList()->AddText(
                            ui::bodyFont(), ui::sp(11.5f),
                            ImVec2(row.x + ui::sp(14.0f), row.y + ui::sp(2.0f)),
                            pal.dim, line);
                    }
                }
                ui::endCard();
            } else if (m_page == 1) {
                // ---------------------------------------------- visual lab
                const float gap = ui::sp(10.0f);
                const float pageH = ImGui::GetWindowHeight()
                    - ImGui::GetCursorPosY() - ImGui::GetStyle().WindowPadding.y;
                const float leftW = std::floor(std::min(ImGui::GetContentRegionAvail().x * 0.42f,
                                                        ui::sp(470.0f)));
                ui::beginCard("Visual controls", "VISUAL CONTROLS", ImVec2(leftW, pageH));
                drawSettingsControls(m_subTab[1]);
                {
                    const float noteH = ui::sp(28.0f);
                    ImGui::SetCursorPos(ImVec2(ImGui::GetStyle().WindowPadding.x,
                                               ImGui::GetWindowHeight() - noteH));
                    ui::sectionLabel("CHANGES APPLY IMMEDIATELY", 1.0f);
                }
                ui::endCard();

                ImGui::SameLine(0.0f, gap);
                ui::beginCard("Synthetic preview", "SYNTHETIC PREVIEW", ImVec2(0.0f, pageH),
                              "LIVE SNAPSHOT");
                {
                    const ImVec2 previewMin = ImGui::GetCursorScreenPos();
                    const ImVec2 previewSize{ ImGui::GetContentRegionAvail().x,
                                              std::max(ui::sp(150.0f),
                                                       ImGui::GetContentRegionAvail().y - ui::sp(8.0f)) };
                    if (isDrawableCanvas(previewSize.x, previewSize.y)) {
                        ImGui::InvisibleButton("EspPreviewCanvas", previewSize);
                    }

                    ImDrawList* draw = ImGui::GetWindowDrawList();
                    const ImVec2 previewMax{ previewMin.x + previewSize.x,
                                             previewMin.y + previewSize.y };
                    draw->PushClipRect(previewMin, previewMax, true);
                    draw->AddRectFilledMultiColor(
                        previewMin, previewMax, ui::rgba(24, 13, 17), ui::rgba(24, 13, 17),
                        ui::rgba(10, 5, 7), ui::rgba(10, 5, 7));

                    // Backdrop grid: enough texture to read as a viewport
                    // without competing with the entity traces.
                    {
                        const ImU32 grid = ui::withAlpha(pal.border, 110);
                        for (int i = 1; i < 6; ++i) {
                            const float gy = previewMin.y + previewSize.y * (i / 6.0f);
                            draw->AddLine(ImVec2(previewMin.x, gy),
                                          ImVec2(previewMax.x, gy), grid, 1.0f);
                        }
                        for (int i = 1; i < 8; ++i) {
                            const float gx = previewMin.x + previewSize.x * (i / 8.0f);
                            draw->AddLine(ImVec2(gx, previewMin.y),
                                          ImVec2(gx, previewMax.y), grid, 1.0f);
                        }
                    }
                    draw->AddRect(previewMin, previewMax, pal.border, ui::sp(8.0f));

                    const auto& players = m_loader.frame().players;
                    const float centerY = previewMin.y + previewSize.y * .54f;
                    const float centerX = previewMin.x + previewSize.x * .5f;
                    const float fovRadius = previewFovRadius(profile.aim.fovPixels,
                                                             previewSize.x, previewSize.y);
                    if (profile.aim.showFovCircle) {
                        draw->AddCircle(ImVec2(centerX, centerY), fovRadius,
                                        ui::rgba(214, 154, 62, 200), 72, 1.4f);
                    }

                    // Centre ticks, the way a capture HUD frames the reticle.
                    draw->AddLine(ImVec2(centerX - ui::sp(7.0f), centerY),
                                  ImVec2(centerX + ui::sp(7.0f), centerY),
                                  ui::withAlpha(pal.goldHi, 120), 1.0f);
                    draw->AddLine(ImVec2(centerX, centerY - ui::sp(7.0f)),
                                  ImVec2(centerX, centerY + ui::sp(7.0f)),
                                  ui::withAlpha(pal.goldHi, 120), 1.0f);

                    const float boxW = ui::sp(21.0f);
                    for (std::size_t i = 0; i < players.size(); ++i) {
                        if (players[i].isLocal || !profile.esp.enabled) continue;
                        const float x = previewMin.x + previewSize.x *
                            (.18f + .64f * static_cast<float>((i * 37u) % 100u) / 100.0f);
                        const float h = std::clamp(previewSize.y *
                            (.62f - players[i].distanceFromLocal * .0007f),
                            ui::sp(52.0f), previewSize.y * .70f);
                        const ImVec2 topLeft{ x - boxW, centerY - h * .5f };
                        const ImVec2 bottomRight{ x + boxW, centerY + h * .5f };
                        const ImU32 color = players[i].isFriend ? pal.ok : pal.err;
                        if (profile.esp.box) {
                            draw->AddRect(topLeft, bottomRight, color, 1.0f, 0, 1.6f);
                        }
                        if (profile.esp.skeleton) {
                            draw->AddLine(ImVec2(x, topLeft.y + h * .18f), ImVec2(x, centerY), color, 1.2f);
                            draw->AddLine(ImVec2(x, centerY),
                                          ImVec2(x - boxW * .70f, bottomRight.y - h * .16f), color, 1.2f);
                            draw->AddLine(ImVec2(x, centerY),
                                          ImVec2(x + boxW * .70f, bottomRight.y - h * .16f), color, 1.2f);
                        }
                        if (profile.esp.healthBar) {
                            const float fill = std::clamp(players[i].health01, 0.0f, 1.0f);
                            const float bx = topLeft.x - ui::sp(6.0f);
                            draw->AddRectFilled(ImVec2(bx, topLeft.y),
                                                ImVec2(bx + ui::sp(3.0f), bottomRight.y),
                                                ui::rgba(20, 11, 14), 1.0f);
                            draw->AddRectFilled(ImVec2(bx, bottomRight.y - h * fill),
                                                ImVec2(bx + ui::sp(3.0f), bottomRight.y),
                                                pal.ok, 1.0f);
                        }
                        if (profile.esp.names) {
                            const ImVec2 ns = ui::bodyFont()->CalcTextSizeA(
                                ui::sp(11.5f), FLT_MAX, 0.0f, players[i].name.c_str());
                            draw->AddText(ui::bodyFont(), ui::sp(11.5f),
                                          ImVec2(x - ns.x * .5f, topLeft.y - ui::sp(17.0f)),
                                          pal.text, players[i].name.c_str());
                        }
                        if (profile.esp.showDist) {
                            char distance[32]{};
                            std::snprintf(distance, sizeof(distance), "%.0fm",
                                          players[i].distanceFromLocal);
                            const ImVec2 ds = ui::monoFont()->CalcTextSizeA(
                                ui::sp(11.0f), FLT_MAX, 0.0f, distance);
                            draw->AddText(ui::monoFont(), ui::sp(11.0f),
                                          ImVec2(x - ds.x * .5f, bottomRight.y + ui::sp(6.0f)),
                                          pal.dim, distance);
                        }
                    }
                    draw->PopClipRect();
                }
                ui::endCard();
            } else if (m_page == 2) {
                // ---------------------------------------------- entities
                const float gap = ui::sp(10.0f);
                const float pageH = ImGui::GetWindowHeight()
                    - ImGui::GetCursorPosY() - ImGui::GetStyle().WindowPadding.y;
                const float contentW = ImGui::GetContentRegionAvail().x;
                const float leftW = std::floor((contentW - gap) * 0.66f);

                ui::beginCard("Entity simulator", "ENTITY SIMULATOR", ImVec2(leftW, pageH),
                              "SYNTHETIC");
                {
                    char count[48];
                    std::snprintf(count, sizeof(count), "%zu active", status.records);
                    ui::fieldRow("Synthetic entities", count);

                    char hz[32];
                    std::snprintf(hz, sizeof(hz), "%.1f Hz", status.updatesPerSecond);
                    ui::fieldRow("Update rate", hz);
                }

                ImGui::Dummy(ImVec2(0.0f, ui::sp(10.0f)));
                ui::sectionLabel("PASSES");
                ImGui::Dummy(ImVec2(0.0f, ui::sp(2.0f)));
                ui::toggleRow("ESP overlay", &m_t.esp);
                ui::toggleRow("Aim visualization", &m_t.aim);
                ui::toggleRow("Radar", &m_t.radar);

                ImGui::Dummy(ImVec2(0.0f, ui::sp(12.0f)));
                ImGui::PushStyleColor(ImGuiCol_Separator, ImGui::ColorConvertU32ToFloat4(pal.border));
                ImGui::Separator();
                ImGui::PopStyleColor();
                ImGui::Dummy(ImVec2(0.0f, ui::sp(6.0f)));

                if (ImGui::BeginTable("entities", 4,
                                      ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
                    ImGui::TableSetupColumn("Entity", ImGuiTableColumnFlags_WidthStretch, 2.0f);
                    ImGui::TableSetupColumn("Distance", ImGuiTableColumnFlags_WidthStretch, 0.7f);
                    ImGui::TableSetupColumn("Health", ImGuiTableColumnFlags_WidthStretch, 0.7f);
                    ImGui::TableSetupColumn("Class", ImGuiTableColumnFlags_WidthStretch, 0.7f);
                    ImGui::TableHeadersRow();
                    for (const auto& entity : m_loader.frame().players) {
                        ImGui::TableNextRow();
                        ImGui::TableNextColumn();
                        ImGui::TextUnformatted(entity.name.c_str());
                        ImGui::TableNextColumn();
                        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(pal.textSoft),
                                           "%.0f m", entity.distanceFromLocal);
                        ImGui::TableNextColumn();
                        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(pal.textSoft),
                                           "%.0f%%", entity.health01 * 100.0f);
                        ImGui::TableNextColumn();
                        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(
                                               entity.isFriend ? pal.ok : pal.err),
                                           "%s", entity.isFriend ? "Friend" : "Entity");
                    }
                    ImGui::EndTable();
                }
                ui::endCard();

                ImGui::SameLine(0.0f, gap);
                ui::beginCard("Selection", "SELECTION", ImVec2(0.0f, pageH), "READ-ONLY");
                {
                    // Detail pane for the first non-local record: the page had a
                    // lot of dead space and this gives the table a subject.
                    const data::Player* picked = nullptr;
                    for (const auto& entity : m_loader.frame().players) {
                        if (!entity.isLocal) { picked = &entity; break; }
                    }
                    if (picked == nullptr) {
                        ui::fieldRow("Target", "none");
                    } else {
                        ui::fieldRow("Name", picked->name.c_str());
                        char dist[32];
                        std::snprintf(dist, sizeof(dist), "%.0f m", picked->distanceFromLocal);
                        ui::fieldRow("Distance", dist);
                        char hp[32];
                        std::snprintf(hp, sizeof(hp), "%.0f%%", picked->health01 * 100.0f);
                        ui::fieldRow("Health", hp);
                        ui::fieldRow("Class", picked->isFriend ? "Friend" : "Entity");

                        ImGui::Dummy(ImVec2(0.0f, ui::sp(14.0f)));
                        ui::sectionLabel("TRACES");
                        ImGui::Dummy(ImVec2(0.0f, ui::sp(4.0f)));
                        const char* const marks[] = { "Box", "Skeleton", "Health", "Name", "Range" };
                        const bool on[] = { profile.esp.box, profile.esp.skeleton,
                                            profile.esp.healthBar, profile.esp.names,
                                            profile.esp.showDist };
                        for (int i = 0; i < 5; ++i) {
                            const ImVec2 row = ImGui::GetCursorScreenPos();
                            ImGui::Dummy(ImVec2(ImGui::GetContentRegionAvail().x, ui::sp(22.0f)));
                            ImDrawList* dl = ImGui::GetWindowDrawList();
                            dl->AddCircleFilled(ImVec2(row.x + ui::sp(3.0f), row.y + ui::sp(11.0f)),
                                                ui::sp(2.4f), on[i] ? pal.gold : pal.borderHi);
                            dl->AddText(ui::bodyFont(), ui::sp(12.0f),
                                        ImVec2(row.x + ui::sp(14.0f), row.y + ui::sp(3.0f)),
                                        on[i] ? pal.textSoft : pal.dim, marks[i]);
                        }
                    }
                }
                ui::endCard();
            } else if (m_page == 3) {
                // ---------------------------------------------- radar preview
                const float pageH = ImGui::GetWindowHeight()
                    - ImGui::GetCursorPosY() - ImGui::GetStyle().WindowPadding.y;
                ui::beginCard("Radar preview", "RADAR PREVIEW", ImVec2(0.0f, pageH), "CONTAINED");
                {
                    ui::toggleRow("Show radar", &m_t.radar);
                    ui::toggleRow("Rotate with camera", &profile.radar.rotateWithCamera);

                    const ImVec2 canvasMin = ImGui::GetCursorScreenPos();
                    const ImVec2 canvasSize{ ImGui::GetContentRegionAvail().x,
                                             std::max(ui::sp(220.0f),
                                                      ImGui::GetContentRegionAvail().y - ui::sp(8.0f)) };
                    if (isDrawableCanvas(canvasSize.x, canvasSize.y)) {
                        ImGui::InvisibleButton("RadarCanvas", canvasSize);
                    }
                    auto preview = profile.radar;
                    preview.enabled = m_t.radar;
                    // The synthetic cluster sits inside 25 m; a full-range sweep
                    // would stack every blip on the centre dot.
                    preview.range = std::min(preview.range, 28.0f);
                    preview.radiusPx = std::clamp(std::min(canvasSize.x, canvasSize.y) * .38f,
                                                  ui::sp(60.0f), ui::sp(180.0f));
                    preview.posPixels = { canvasMin.x + canvasSize.x * .5f,
                                          canvasMin.y + canvasSize.y * .5f };

                    data::MockGameFeed radarFeed;
                    radarFeed.setSnapshot(m_loader.frame().players,
                                          m_loader.frame().frame,
                                          m_loader.frame().viewport);

                    esp::CameraState camera{};
                    const auto& framePlayers = m_loader.frame().players;
                    const auto local = std::find_if(framePlayers.begin(), framePlayers.end(),
                                                    [](const auto& q) { return q.isLocal; });
                    if (local != framePlayers.end()) {
                        camera.pos = local->origin;
                        camera.yawRad = local->yawRad;
                    }

                    // Draw into the window list so the clip rect below applies.
                    ImDrawList* draw = ImGui::GetWindowDrawList();
                    const ImVec2 canvasMax{ canvasMin.x + canvasSize.x,
                                            canvasMin.y + canvasSize.y };
                    draw->PushClipRect(canvasMin, canvasMax, true);
                    draw->AddRectFilled(canvasMin, canvasMax, ui::rgba(16, 9, 12), ui::sp(8.0f));
                    draw->AddRect(canvasMin, canvasMax, pal.border, ui::sp(8.0f));
                    radar::render(radarFeed, camera, preview, draw);
                    draw->PopClipRect();
                }
                ui::endCard();
            } else if (m_page == 5) {
                // ---------------------------------------------- profiles
                const float gap = ui::sp(10.0f);
                const float pageH = ImGui::GetWindowHeight()
                    - ImGui::GetCursorPosY() - ImGui::GetStyle().WindowPadding.y;
                const float contentW = ImGui::GetContentRegionAvail().x;
                const float leftW = std::floor((contentW - gap) * 0.58f);

                static char nameBuf[64] = "default";
                if (std::strcmp(m_app.activeProfileName().c_str(), nameBuf) != 0 &&
                    ImGui::IsWindowAppearing()) {
                    std::snprintf(nameBuf, sizeof(nameBuf), "%s",
                                  m_app.activeProfileName().c_str());
                }

                ui::beginCard("Active profile", "ACTIVE PROFILE", ImVec2(leftW, pageH),
                              "LOCAL ONLY");
                ui::fieldRow("Loaded", m_app.activeProfileName().c_str());
                ui::fieldRow("Schema", "3");
                ui::fieldRow("Directory", "%APPDATA%\\KRUNKEER\\profiles");
                {
                    const auto path = m_app.config().profilePath(nameBuf);
                    ui::fieldRow("File", path.filename().string().c_str());
                }

                ImGui::Dummy(ImVec2(0.0f, ui::sp(14.0f)));
                ui::textField("PROFILE NAME", nameBuf, static_cast<int>(sizeof(nameBuf)),
                              "default");

                ImGui::Dummy(ImVec2(0.0f, ui::sp(16.0f)));
                if (ui::primaryButton("Save profile", ImVec2(ui::sp(158.0f), ui::sp(38.0f)))) {
                    profile.name = nameBuf;
                    const core::Status saved = m_app.config().save(profile, nameBuf);
                    if (saved) m_app.setActiveProfileName(nameBuf);
                    else m_app.logger().warn("Profile save failed: " + saved.error().message);
                }
                ImGui::SameLine(0.0f, ui::sp(10.0f));
                if (ui::ghostButton("Reload profile", ImVec2(ui::sp(158.0f), ui::sp(38.0f)))) {
                    const core::Status reloaded = m_app.config().reloadActive(nameBuf);
                    if (reloaded) m_app.setActiveProfileName(nameBuf);
                    else m_app.logger().warn("Profile reload failed: " + reloaded.error().message);
                }

                ImGui::Dummy(ImVec2(0.0f, ui::sp(18.0f)));
                ImGui::PushStyleColor(ImGuiCol_Separator, ImGui::ColorConvertU32ToFloat4(pal.border));
                ImGui::Separator();
                ImGui::PopStyleColor();
                ImGui::Dummy(ImVec2(0.0f, ui::sp(10.0f)));
                ui::sectionLabel("LOADED VALUES");
                ImGui::Dummy(ImVec2(0.0f, ui::sp(4.0f)));
                ui::toggleRow("ESP pass", &m_t.esp);
                ui::toggleRow("Aim pass", &m_t.aim);
                ui::toggleRow("Radar pass", &m_t.radar);
                {
                    char range[32];
                    std::snprintf(range, sizeof(range), "%.0f m", profile.esp.maxDistance);
                    ui::fieldRow("Max distance", range);
                    char fov[32];
                    std::snprintf(fov, sizeof(fov), "%.0f px", profile.aim.fovPixels);
                    ui::fieldRow("Aim FOV", fov);
                }
                ui::endCard();

                ImGui::SameLine(0.0f, gap);
                ui::beginCard("Storage", "STORAGE", ImVec2(0.0f, pageH), "JSON");
                {
                    const char* const facts[] = {
                        "One file per profile",
                        "Atomic write, temp then rename",
                        "Corrupt files fall back to defaults",
                        "Nothing leaves this machine",
                    };
                    const char* const notes[] = {
                        "profiles/*.json", "no partial files", "startup never fails", "no network",
                    };
                    for (int i = 0; i < 4; ++i) {
                        const ImVec2 row = ImGui::GetCursorScreenPos();
                        const float rowH = ui::sp(40.0f);
                        ImGui::Dummy(ImVec2(ImGui::GetContentRegionAvail().x, rowH));
                        ImDrawList* dl = ImGui::GetWindowDrawList();
                        const float dotX = row.x + ui::sp(5.0f);
                        const float dotY = row.y + rowH * 0.5f;
                        if (i + 1 < 4) {
                            dl->AddLine(ImVec2(dotX, dotY + ui::sp(6.0f)),
                                        ImVec2(dotX, dotY + rowH - ui::sp(6.0f)),
                                        pal.border, 1.0f);
                        }
                        dl->AddCircleFilled(ImVec2(dotX, dotY), ui::sp(2.8f),
                                            i == 0 ? pal.gold : pal.borderHi);
                        dl->AddText(ui::bodyFont(), ui::sp(12.0f),
                                    ImVec2(row.x + ui::sp(18.0f), dotY - ui::sp(12.0f)),
                                    pal.textSoft, facts[i]);
                        dl->AddText(ui::bodyFont(), ui::sp(10.5f),
                                    ImVec2(row.x + ui::sp(18.0f), dotY + ui::sp(1.0f)),
                                    pal.dim, notes[i]);
                    }

                    ImGui::Dummy(ImVec2(0.0f, ui::sp(10.0f)));
                    ui::sectionLabel("SHORTCUTS");
                    ImGui::Dummy(ImVec2(0.0f, ui::sp(2.0f)));
                    ui::fieldRow("Menu", "INSERT / F1");
                    ui::fieldRow("ESP", "F2");
                    ui::fieldRow("Aim", "F3");
                    ui::fieldRow("Radar", "F4");
                    ui::fieldRow("Exit", "END");
                }
                ui::endCard();
            } else if (m_page == 6) {
                // ---------------------------------------------- settings
                const float gap = ui::sp(10.0f);
                const float pageH = ImGui::GetWindowHeight()
                    - ImGui::GetCursorPosY() - ImGui::GetStyle().WindowPadding.y;
                const float contentW = ImGui::GetContentRegionAvail().x;
                const float leftW = std::floor((contentW - gap) * 0.58f);

                ui::beginCard("Appearance", "APPEARANCE", ImVec2(leftW, pageH), "LIVE");
                ui::toggleRow("Show performance summary", &profile.ui.showProfiler);
                ui::toggleRow("Show log panel", &profile.ui.showLog);
                ui::toggleRow("Vertical sync", &profile.app.vsync);
                ImGui::Dummy(ImVec2(0.0f, ui::sp(10.0f)));
                ui::sectionLabel("SCALE");
                ImGui::Dummy(ImVec2(0.0f, ui::sp(2.0f)));
                ui::sliderRow("UI scale", &profile.ui.uiScale, 0.75f, 1.5f, "%.2f");
                {
                    float cap = static_cast<float>(profile.app.targetFps);
                    if (ui::sliderRowRet("Frame cap", &cap, 0.0f, 240.0f, "%.0f")) {
                        profile.app.targetFps = static_cast<int>(cap);
                    }
                }
                ui::endCard();

                ImGui::SameLine(0.0f, gap);
                ui::beginCard("Build", "BUILD", ImVec2(0.0f, pageH), "0.2.0");
                ui::fieldRow("Version", "0.2.0");
                ui::fieldRow("Renderer", "Direct3D 11");
                ui::fieldRow("ImGui", "1.93.0");
                ui::fieldRow("Theme", profile.app.theme.c_str());
                ui::fieldRow("Data", "synthetic");

                ImGui::Dummy(ImVec2(0.0f, ui::sp(14.0f)));
                ui::sectionLabel("NOTES");
                ImGui::Dummy(ImVec2(0.0f, ui::sp(4.0f)));
                ImGui::PushFont(ui::bodyFont(), ui::sp(11.5f));
                ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(pal.dim));
                ImGui::TextWrapped("Settings are saved with the profile. The menu is drawn on "
                                   "the host window; ESP, aim and radar traces draw over it while "
                                   "the menu is open.");
                ImGui::PopStyleColor();
                ImGui::PopFont();
                ui::endCard();
            } else {
                // ---------------------------------------------- dashboard
                const float gap = ui::sp(10.0f);

                if (m_subTab[0] == 0) {
                    const float contentW = ImGui::GetContentRegionAvail().x;
                    const float pageH = ImGui::GetWindowHeight()
                        - ImGui::GetCursorPosY() - ImGui::GetStyle().WindowPadding.y;
                    const float rowH = ui::sp(200.0f);
                    const float leftW = std::floor((contentW - gap) * 0.56f);

                    ui::beginCard("Overview", "OVERVIEW", ImVec2(leftW, rowH));
                    ImGui::PushFont(ui::bodyFont(), 12.5f);
                    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(pal.textSoft));
                    ImGui::TextWrapped("A standalone visual sandbox powered by a synthetic provider. "
                                       "Every entity, camera and frame is generated locally; nothing "
                                       "touches a live process.");
                    ImGui::PopStyleColor();
                    ImGui::PopFont();

                    ImGui::Dummy(ImVec2(0.0f, ui::sp(12.0f)));
                    ui::fieldRow("Active provider", status.provider.c_str());
                    {
                        char rec[32];
                        std::snprintf(rec, sizeof(rec), "%zu", status.records);
                        ui::fieldRow("Synthetic records", rec);
                    }
                    {
                        char hz[32];
                        std::snprintf(hz, sizeof(hz), "%.1f Hz", status.updatesPerSecond);
                        ui::fieldRow("Update rate", hz);
                    }
                    ui::endCard();

                    ImGui::SameLine(0.0f, gap);
                    ui::beginCard("Performance", "PERFORMANCE", ImVec2(0.0f, rowH), "LIVE");
                    {
                        char big[32];
                        std::snprintf(big, sizeof(big), "%.0f", m_app.frames().Fps());
                        const ImVec2 bp = ImGui::GetCursorScreenPos();
                        ImGui::Dummy(ImVec2(ImGui::GetContentRegionAvail().x, ui::sp(44.0f)));
                        ImGui::GetWindowDrawList()->AddText(ui::monoFont(), ui::sp(36.0f), bp,
                                                            pal.goldHi, big);
                        const float numW = ui::monoFont()->CalcTextSizeA(
                            ui::sp(36.0f), FLT_MAX, 0.0f, big).x;
                        ui::trackedText(ImGui::GetWindowDrawList(), ui::semiFont(), ui::sp(10.0f),
                                        ImVec2(bp.x + numW + ui::sp(8.0f),
                                               bp.y + ui::sp(24.0f)),
                                        pal.dim, "FPS", ui::sp(1.4f));
                    }

                    char frameMs[32];
                    std::snprintf(frameMs, sizeof(frameMs), "%.2f ms",
                                  m_app.frames().AverageFrameMs());
                    ui::fieldRow("Frame time", frameMs);

                    char valid[48];
                    std::snprintf(valid, sizeof(valid), "%zu rejected", status.validationErrors);
                    ui::fieldRow("Validation", valid);

                    if (!status.running) {
                        ImGui::Dummy(ImVec2(0.0f, ui::sp(8.0f)));
                        if (ui::primaryButton("Start provider",
                                              ImVec2(ImGui::GetContentRegionAvail().x, ui::sp(36.0f)))) {
                            (void)m_loader.start();
                        }
                    }
                    ui::endCard();

                    const float lowerH = pageH - rowH - gap;
                    ImGui::SetCursorPos(ImVec2(ImGui::GetStyle().WindowPadding.x,
                                               rowH + gap));
                    ui::beginCard("Pipeline", "PIPELINE STAGES", ImVec2(leftW, lowerH), "SYNTHETIC");
                    const char* const stages[] = {
                        "Provider ticks", "Validation", "Snapshot", "Renderer",
                    };
                    const char* const stageNotes[] = {
                        "synthetic feed", "schema checked", "immutable copy", "drawn each frame",
                    };
                    for (int i = 0; i < 4; ++i) {
                        const ImVec2 sp0 = ImGui::GetCursorScreenPos();
                        const float rowH2 = ui::sp(32.0f);
                        ImGui::Dummy(ImVec2(ImGui::GetContentRegionAvail().x, rowH2));
                        ImDrawList* dl0 = ImGui::GetWindowDrawList();
                        const float dotX = sp0.x + ui::sp(5.0f);
                        const float dotY = sp0.y + rowH2 * 0.5f;
                        if (i + 1 < 4) {
                            dl0->AddLine(ImVec2(dotX, dotY + ui::sp(6.0f)),
                                         ImVec2(dotX, dotY + rowH2 - ui::sp(6.0f)),
                                         pal.border, 1.0f);
                        }
                        dl0->AddCircleFilled(ImVec2(dotX, dotY), ui::sp(2.8f),
                                             i == 0 ? pal.gold : pal.borderHi);
                        ui::trackedText(dl0, ui::semiFont(), ui::sp(10.0f),
                                        ImVec2(sp0.x + ui::sp(18.0f), dotY - ui::sp(4.5f)),
                                        pal.textSoft, stages[i], ui::sp(1.2f));
                        const float nw = ui::trackedWidth(ui::semiFont(), ui::sp(9.5f),
                                                          stageNotes[i], ui::sp(1.0f));
                        ui::trackedText(dl0, ui::semiFont(), ui::sp(9.5f),
                                        ImVec2(sp0.x + ImGui::GetContentRegionAvail().x - nw,
                                               dotY - ui::sp(4.0f)),
                                        ui::withAlpha(pal.dim, 170), stageNotes[i], ui::sp(1.0f));
                    }
                    ui::endCard();

                    ImGui::SameLine(0.0f, gap);
                    ui::beginCard("Session", "SESSION", ImVec2(0.0f, lowerH), "LOCAL");
                    ui::fieldRow("Profile", profile.name.c_str());
                    {
                        char res[32];
                        std::snprintf(res, sizeof(res), "%d x %d", m_win.width(), m_win.height());
                        ui::fieldRow("Viewport", res);
                    }
                    ui::fieldRow("Renderer", "Direct3D 11");

                    ImGui::Dummy(ImVec2(0.0f, ui::sp(10.0f)));
                    ui::sectionLabel("TOGGLES");
                    ImGui::Dummy(ImVec2(0.0f, ui::sp(2.0f)));
                    ui::toggleRow("ESP pass", &m_t.esp);
                    ui::toggleRow("Aim pass", &m_t.aim);
                    ui::toggleRow("Radar pass", &m_t.radar);
                    ui::endCard();
                } else {
                    ui::beginCard("Entities", "SYNTHETIC ENTITIES", ImVec2(0.0f, 0.0f), "READ-ONLY");
                    if (ImGui::BeginTable("dash_entities", 4,
                                          ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
                        ImGui::TableSetupColumn("Entity", ImGuiTableColumnFlags_WidthStretch, 2.2f);
                        ImGui::TableSetupColumn("Distance", ImGuiTableColumnFlags_WidthStretch, 0.8f);
                        ImGui::TableSetupColumn("Health", ImGuiTableColumnFlags_WidthStretch, 0.8f);
                        ImGui::TableSetupColumn("Class", ImGuiTableColumnFlags_WidthStretch, 0.8f);
                        ImGui::TableHeadersRow();
                        for (const auto& entity : m_loader.frame().players) {
                            ImGui::TableNextRow();
                            ImGui::TableNextColumn();
                            ImGui::TextUnformatted(entity.name.c_str());
                            ImGui::TableNextColumn();
                            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(pal.textSoft),
                                               "%.0f m", entity.distanceFromLocal);
                            ImGui::TableNextColumn();
                            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(pal.textSoft),
                                               "%.0f%%", entity.health01 * 100.0f);
                            ImGui::TableNextColumn();
                            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(
                                                   entity.isFriend ? pal.ok : pal.err),
                                               "%s", entity.isFriend ? "Friend" : "Entity");
                        }
                        ImGui::EndTable();
                    }
                    ui::endCard();
                }
            }
        }
        ImGui::EndChild();

        // Footer: a hairline, then the numbers in the mono face.
        ImGui::PushStyleColor(ImGuiCol_Separator, ImGui::ColorConvertU32ToFloat4(pal.border));
        ImGui::Separator();
        ImGui::PopStyleColor();

        char foot[128];
        std::snprintf(foot, sizeof(foot), "%.1f fps  \xC2\xB7  %.2f ms",
                      m_app.frames().Fps(), m_app.frames().AverageFrameMs());
        ImGui::PushFont(ui::monoFont(), 11.0f);
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(pal.dim), "%s", foot);
        ImGui::PopFont();

        const char* right = status.running ? "PROVIDER LIVE" : "PROVIDER STOPPED";
        const ImVec2 fp = ImGui::GetWindowPos();
        const float fw = ImGui::GetWindowWidth();
        const float rightW = ui::trackedWidth(ui::semiFont(), ui::sp(9.5f), right, ui::sp(1.4f));
        ui::trackedText(ImGui::GetWindowDrawList(), ui::semiFont(), ui::sp(9.5f),
                        ImVec2(fp.x + fw - ui::sp(14.0f) - rightW,
                               fp.y + ImGui::GetWindowHeight() - ui::sp(23.0f)),
                        status.running ? pal.ok : pal.dim, right, ui::sp(1.4f));
    }
    ImGui::EndChild();

    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
}

} // namespace krk::features::overlay
