#pragma once
//
// core/Config.h
//
// JSON-backed configuration: application settings, visualization
// preferences, UI preferences, and named user profiles.
//
// Persistence lives in %APPDATA%/KRUNKEER/profiles/<name>.json. Loading is
// total: a missing file, a malformed file, or a wrong-typed field yields
// defaults rather than an exception, and every numeric value is clamped by
// sanitize() before it reaches the renderer.
//

#include "core/Error.h"
#include "core/Math.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace krk::core {

class Logger;

inline constexpr int kProfileSchemaVersion = 1;

struct Color4 {
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float a = 1.0f;
};

struct HotkeyBindings {
    std::uint32_t toggleOverlay = 0x70; // VK_F1
    std::uint32_t toggleEsp     = 0x71; // VK_F2
    std::uint32_t toggleAim     = 0x72; // VK_F3
    std::uint32_t toggleRadar   = 0x73; // VK_F4
    std::uint32_t toggleUi      = 0x2D; // VK_INSERT
    std::uint32_t exitApp       = 0x23; // VK_END
};

// Application settings.
struct AppSettings {
    bool   vsync       = true;
    bool   showProfiler = true;
    int    targetFps   = 0;      // 0 = uncapped
    std::string theme  = "dark";
};

// Visualization preferences.
struct EspSettings {
    bool     enabled   = true;
    bool     names     = true;
    bool     box       = true;
    bool     skeleton  = true;
    bool     healthBar = true;
    bool     showDist  = true;
    float    maxDistance = 200.0f;
    Color4   boxColor   = { 0.20f, 0.95f, 0.30f, 0.95f };
    Color4   nameColor  = { 1.00f, 1.00f, 1.00f, 0.95f };
    Color4   boneColor  = { 0.95f, 0.95f, 0.95f, 0.85f };
    Color4   healthColor= { 0.20f, 0.95f, 0.30f, 0.95f };
    Color4   distColor  = { 0.85f, 0.85f, 0.85f, 0.85f };
};

struct AimSettings {
    bool     enabled   = true;
    bool     showFovCircle = true;
    float    fovPixels = 120.0f;
    float    smoothing = 6.0f;   // higher = slower smoothing
    float    sensitivity = 1.0f;
    int      targetBone = 0;     // 0=head, 1=chest, 2=feet
    Color4   fovColor = { 0.95f, 0.80f, 0.20f, 0.95f };
};

struct RadarSettings {
    bool     enabled   = true;
    float    range     = 60.0f;
    Vec2     posPixels = { 24.0f, 24.0f };
    float    radiusPx  = 120.0f;
    bool     rotateWithCamera = true;
    Color4   bgColor   = { 0.05f, 0.05f, 0.08f, 0.70f };
    Color4   borderColor={ 0.85f, 0.85f, 0.85f, 0.95f };
    Color4   selfColor = { 0.20f, 0.85f, 1.00f, 1.00f };
    Color4   enemyColor= { 0.95f, 0.30f, 0.30f, 1.00f };
    Color4   friendColor={0.30f, 0.95f, 0.45f, 1.00f };
};

// UI preferences.
struct UiSettings {
    bool       showProfiler = true;
    bool       showLog      = false;
    Color4     windowBg     = { 0.05f, 0.06f, 0.08f, 0.90f };
    float      uiScale      = 1.0f;
};

// A complete, self-contained user profile.
struct Profile {
    int           schemaVersion = kProfileSchemaVersion;
    std::string   name = "default";
    AppSettings   app{};
    EspSettings   esp{};
    AimSettings   aim{};
    RadarSettings radar{};
    UiSettings    ui{};
    HotkeyBindings hot{};
};

// Outcome of sanitize(): how many values were corrected and why.
struct SanitizeReport {
    std::size_t              fixes = 0;
    std::vector<std::string> notes;
};

// Clamps every numeric field into its supported range, replaces non-finite
// floats, and repairs empty names / out-of-range virtual-key codes. Mutates
// in place and never throws; the profile is always usable afterwards.
SanitizeReport sanitize(Profile& profile) noexcept;

class ConfigStore {
public:
    explicit ConfigStore(Logger& log);
    ConfigStore(Logger& log, std::filesystem::path profileDirectory);
    ~ConfigStore();

    ConfigStore(const ConfigStore&) = delete;
    ConfigStore& operator=(const ConfigStore&) = delete;

    // %APPDATA%/KRUNKEER/profiles/<name>.json (or the injected directory).
    std::filesystem::path profilePath(std::string_view name) const;

    // Parse and sanitize a profile. Returns NotFound / IoFailure /
    // ParseFailure instead of throwing or silently resetting the caller.
    Result<Profile> load(std::string_view name);

    // Convenience for startup paths: never fails, logs the reason, and
    // installs the result as the active profile.
    Profile loadOrDefaults(std::string_view name);

    // Atomic write: temp file + rename, so a crash mid-write cannot leave a
    // truncated profile behind.
    Status save(const Profile& profile, std::string_view name);

    Status reloadActive(const std::string& name);

    Profile&       mutableActive() noexcept { return m_active; }
    const Profile& active() const noexcept { return m_active; }

private:
    Logger*               m_log = nullptr;
    Profile               m_active{};
    std::filesystem::path m_roamingDir{};
};

} // namespace krk::core
