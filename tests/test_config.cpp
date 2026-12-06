// Config: defaults, round-trip, invalid input, clamping, atomic writes.

#include "TestHarness.h"
#include "core/Config.h"
#include "core/Logger.h"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>

using namespace krk::core;

namespace {

Logger silentLogger() {
    LoggerOptions opts{};
    opts.name    = "test";
    opts.console = false;
    return Logger(std::move(opts));
}

class TemporaryProfiles {
public:
    TemporaryProfiles() {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        m_path = std::filesystem::temp_directory_path() /
                 ("KRUNKEER_tests_" + std::to_string(stamp));
    }
    ~TemporaryProfiles() {
        std::error_code ec;
        std::filesystem::remove_all(m_path, ec);
    }
    const std::filesystem::path& path() const noexcept { return m_path; }

private:
    std::filesystem::path m_path;
};

} // namespace

KRK_TEST(Config_RoundTrip) {
    TemporaryProfiles temp;
    Logger log = silentLogger();
    ConfigStore store(log, temp.path());

    Profile original = store.active();
    original.name = "ut_round_trip";
    original.app.vsync = false;
    original.app.targetFps = 144;
    original.app.theme = "obsidian";
    original.esp.enabled = false;
    original.esp.names = false;
    original.esp.maxDistance = 87.5f;
    original.esp.boxColor = { 0.1f, 0.2f, 0.3f, 0.4f };
    original.aim.fovPixels = 222.0f;
    original.aim.targetBone = 2;
    original.radar.range = 33.0f;
    original.radar.posPixels = { 7.0f, 9.0f };
    original.ui.uiScale = 1.25f;

    const Status saved = store.save(original, "ut_round_trip");
    KRK_REQUIRE(saved);

    const Result<Profile> loaded = store.load("ut_round_trip");
    KRK_REQUIRE(loaded);

    KRK_REQUIRE_EQ(loaded->app.vsync, false);
    KRK_REQUIRE_EQ(loaded->app.targetFps, 144);
    KRK_REQUIRE_EQ(loaded->app.theme, "obsidian");
    KRK_REQUIRE_EQ(loaded->esp.enabled, false);
    KRK_REQUIRE_EQ(loaded->esp.names, false);
    KRK_REQUIRE_NEAR(loaded->esp.maxDistance, 87.5f, 1e-3);
    KRK_REQUIRE_NEAR(loaded->esp.boxColor.b, 0.3f, 1e-3);
    KRK_REQUIRE_NEAR(loaded->aim.fovPixels, 222.0f, 1e-3);
    KRK_REQUIRE_EQ(loaded->aim.targetBone, 2);
    KRK_REQUIRE_NEAR(loaded->radar.posPixels.x, 7.0f, 1e-3);
    KRK_REQUIRE_NEAR(loaded->ui.uiScale, 1.25f, 1e-3);
}

KRK_TEST(Config_MissingProfile_ReportsNotFoundAndDefaults) {
    TemporaryProfiles temp;
    Logger log = silentLogger();
    ConfigStore store(log, temp.path());

    const Result<Profile> missing = store.load("__definitely_not_there__");
    KRK_REQUIRE(!missing);
    KRK_REQUIRE_EQ(missing.code(), ErrorCode::NotFound);

    const Profile fallback = store.loadOrDefaults("__definitely_not_there__");
    KRK_REQUIRE_EQ(fallback.esp.enabled, true);
    KRK_REQUIRE(fallback.esp.maxDistance > 0.0f);
    KRK_REQUIRE_EQ(store.active().esp.enabled, true);
}

KRK_TEST(Config_InvalidFieldType_Defaults) {
    TemporaryProfiles temp;
    Logger log = silentLogger();
    ConfigStore store(log, temp.path());
    std::filesystem::create_directories(temp.path());

    {
        std::ofstream profile(store.profilePath("invalid"), std::ios::binary);
        profile << R"({"esp":{"enabled":"yes","maxDistance":42.0}})";
    }

    const Result<Profile> loaded = store.load("invalid");
    KRK_REQUIRE(loaded);
    // Wrong type keeps the default instead of resetting the whole profile.
    KRK_REQUIRE_EQ(loaded->esp.enabled, true);
    KRK_REQUIRE_NEAR(loaded->esp.maxDistance, 42.0f, 1e-3);
}

KRK_TEST(Config_MalformedJson_IsRejectedSafely) {
    TemporaryProfiles temp;
    Logger log = silentLogger();
    ConfigStore store(log, temp.path());
    std::filesystem::create_directories(temp.path());

    {
        std::ofstream profile(store.profilePath("broken"), std::ios::binary);
        profile << "{ this is not json";
    }

    const Result<Profile> loaded = store.load("broken");
    KRK_REQUIRE(!loaded);
    KRK_REQUIRE_EQ(loaded.code(), ErrorCode::ParseFailure);

    const Profile fallback = store.loadOrDefaults("broken");
    KRK_REQUIRE_EQ(fallback.esp.enabled, true);
}

KRK_TEST(Config_ClampsOutOfRangeValues) {
    TemporaryProfiles temp;
    Logger log = silentLogger();
    ConfigStore store(log, temp.path());
    std::filesystem::create_directories(temp.path());

    {
        std::ofstream profile(store.profilePath("wild"), std::ios::binary);
        profile << R"({
            "esp":   { "maxDistance": 1.0e30 },
            "aim":   { "fovPixels": -500.0, "smoothing": 1.0e9, "targetBone": 99 },
            "radar": { "range": 0.0, "radiusPx": -12.0 },
            "ui":    { "uiScale": -3.0 },
            "hotkeys": { "toggleEsp": 4000 }
        })";
    }

    const Result<Profile> loaded = store.load("wild");
    KRK_REQUIRE(loaded);
    KRK_REQUIRE_NEAR(loaded->esp.maxDistance, 10000.0f, 1e-1);
    KRK_REQUIRE_NEAR(loaded->aim.fovPixels, 1.0f, 1e-3);
    KRK_REQUIRE_NEAR(loaded->aim.smoothing, 240.0f, 1e-3);
    KRK_REQUIRE_EQ(loaded->aim.targetBone, 2);
    KRK_REQUIRE_NEAR(loaded->radar.range, 0.1f, 1e-3);
    KRK_REQUIRE_NEAR(loaded->radar.radiusPx, 8.0f, 1e-3);
    KRK_REQUIRE_NEAR(loaded->ui.uiScale, 0.5f, 1e-3);
    KRK_REQUIRE_EQ(loaded->hot.toggleEsp, 0x71u); // out-of-range value rejected, default kept
}

KRK_TEST(Config_SanitizeRepairsNonFiniteAndReports) {
    Profile p{};
    p.esp.maxDistance = std::nanf("");
    p.aim.fovPixels = -1.0f;
    p.name.clear();
    p.hot.exitApp = 0;

    const SanitizeReport report = sanitize(p);
    KRK_REQUIRE(report.fixes >= 4);
    KRK_REQUIRE_EQ(p.name, std::string("default"));
    KRK_REQUIRE_NEAR(p.esp.maxDistance, 1.0f, 1e-3);
    KRK_REQUIRE_NEAR(p.aim.fovPixels, 1.0f, 1e-3);
    KRK_REQUIRE_EQ(p.hot.exitApp, 0x23u);
}

KRK_TEST(Config_ProfilePathRejectsTraversal) {
    TemporaryProfiles temp;
    Logger log = silentLogger();
    ConfigStore store(log, temp.path());

    const auto path = store.profilePath("../../etc/passwd");
    KRK_REQUIRE_EQ(path.parent_path(), temp.path());
    KRK_REQUIRE_EQ(path.filename().string(), std::string("passwd.json"));

    KRK_REQUIRE_EQ(store.profilePath("..").filename().string(), std::string("default.json"));
    KRK_REQUIRE_EQ(store.profilePath("").filename().string(), std::string("default.json"));
}

KRK_TEST(Config_SaveIsAtomicAndLeavesNoTempFile) {
    TemporaryProfiles temp;
    Logger log = silentLogger();
    ConfigStore store(log, temp.path());

    Profile p = store.active();
    KRK_REQUIRE(store.save(p, "atomic"));

    const auto file = store.profilePath("atomic");
    KRK_REQUIRE(std::filesystem::exists(file));

    auto tempFile = file;
    tempFile += ".tmp";
    KRK_REQUIRE(!std::filesystem::exists(tempFile));

    // Overwriting an existing profile must succeed too.
    p.ui.uiScale = 1.4f;
    KRK_REQUIRE(store.save(p, "atomic"));
    const Result<Profile> reloaded = store.load("atomic");
    KRK_REQUIRE(reloaded);
    KRK_REQUIRE_NEAR(reloaded->ui.uiScale, 1.4f, 1e-3);
}
