#include "core/Config.h"
#include "core/Logger.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <type_traits>
#include <utility>

#include <nlohmann/json.hpp>

namespace krk::core {
namespace {

using json = nlohmann::json;

// ---------------------------------------------------------------------------
// Directory discovery
// ---------------------------------------------------------------------------

std::filesystem::path roamingRoot() {
    std::filesystem::path p;
    if (const char* app = std::getenv("APPDATA"); app != nullptr && *app != '\0') {
        p = std::filesystem::path(app);
    } else {
        std::error_code ec;
        p = std::filesystem::current_path(ec);
        if (ec) p = ".";
    }
    p /= "KRUNKEER";
    p /= "profiles";
    return p;
}

// ---------------------------------------------------------------------------
// Type-checked JSON readers. A wrong type leaves the default in place
// instead of throwing and discarding the whole profile.
// ---------------------------------------------------------------------------

bool readBool(const json& j, const char* key, bool& out) {
    const auto it = j.find(key);
    if (it == j.end() || !it->is_boolean()) return false;
    out = it->get<bool>();
    return true;
}

bool readFloat(const json& j, const char* key, float& out) {
    const auto it = j.find(key);
    if (it == j.end() || !it->is_number()) return false;
    out = it->get<float>();
    return true;
}

bool readInt(const json& j, const char* key, int& out) {
    const auto it = j.find(key);
    if (it == j.end() || !it->is_number_integer()) return false;
    out = static_cast<int>(it->get<std::int64_t>());
    return true;
}

bool readVk(const json& j, const char* key, std::uint32_t& out) {
    const auto it = j.find(key);
    if (it == j.end() || !it->is_number_integer()) return false;
    const std::int64_t value = it->get<std::int64_t>();
    if (value <= 0 || value > 254) return false;
    out = static_cast<std::uint32_t>(value);
    return true;
}

void readColor(const json& j, const char* key, Color4& out) {
    const auto it = j.find(key);
    if (it == j.end() || !it->is_object()) return;
    readFloat(*it, "r", out.r);
    readFloat(*it, "g", out.g);
    readFloat(*it, "b", out.b);
    readFloat(*it, "a", out.a);
}

json writeColor(const Color4& c) {
    return json{ { "r", c.r }, { "g", c.g }, { "b", c.b }, { "a", c.a } };
}

// ---------------------------------------------------------------------------
// Sanitize helpers
// ---------------------------------------------------------------------------

template <class T>
bool clampTo(T& value, T low, T high) noexcept {
    if constexpr (std::is_floating_point_v<T>) {
        if (!std::isfinite(value)) { value = low; return true; }
    }
    if (value < low)  { value = low;  return true; }
    if (value > high) { value = high; return true; }
    return false;
}

bool clampColor(Color4& c) noexcept {
    bool changed = false;
    changed = clampTo(c.r, 0.0f, 1.0f) || changed;
    changed = clampTo(c.g, 0.0f, 1.0f) || changed;
    changed = clampTo(c.b, 0.0f, 1.0f) || changed;
    changed = clampTo(c.a, 0.0f, 1.0f) || changed;
    return changed;
}

} // namespace

// ---------------------------------------------------------------------------
// sanitize
// ---------------------------------------------------------------------------

SanitizeReport sanitize(Profile& p) noexcept {
    SanitizeReport report{};
    auto fix = [&report](bool changed, const char* what) {
        if (!changed) return;
        ++report.fixes;
        if (report.notes.size() < 32) {
            try { report.notes.emplace_back(what); } catch (...) {}
        }
    };

    if (p.schemaVersion <= 0) { p.schemaVersion = kProfileSchemaVersion; fix(true, "schemaVersion"); }
    if (p.name.empty() || p.name == "." || p.name == "..") { p.name = "default"; fix(true, "name"); }

    fix(clampTo(p.app.targetFps, 0, 1000), "app.targetFps");
    if (p.app.theme.empty()) { p.app.theme = "dark"; fix(true, "app.theme"); }

    fix(clampTo(p.esp.maxDistance, 1.0f, 10000.0f), "esp.maxDistance");
    fix(clampColor(p.esp.boxColor), "esp.boxColor");
    fix(clampColor(p.esp.nameColor), "esp.nameColor");
    fix(clampColor(p.esp.boneColor), "esp.boneColor");
    fix(clampColor(p.esp.healthColor), "esp.healthColor");
    fix(clampColor(p.esp.distColor), "esp.distColor");

    fix(clampTo(p.aim.fovPixels, 1.0f, 4000.0f), "aim.fovPixels");
    fix(clampTo(p.aim.smoothing, 0.0f, 240.0f), "aim.smoothing");
    fix(clampTo(p.aim.sensitivity, 0.05f, 20.0f), "aim.sensitivity");
    fix(clampTo(p.aim.targetBone, 0, 2), "aim.targetBone");
    fix(clampColor(p.aim.fovColor), "aim.fovColor");

    fix(clampTo(p.radar.range, 0.1f, 5000.0f), "radar.range");
    fix(clampTo(p.radar.radiusPx, 8.0f, 2000.0f), "radar.radiusPx");
    fix(clampTo(p.radar.posPixels.x, -20000.0f, 20000.0f), "radar.posX");
    fix(clampTo(p.radar.posPixels.y, -20000.0f, 20000.0f), "radar.posY");
    fix(clampColor(p.radar.bgColor), "radar.bgColor");
    fix(clampColor(p.radar.borderColor), "radar.borderColor");
    fix(clampColor(p.radar.selfColor), "radar.selfColor");
    fix(clampColor(p.radar.enemyColor), "radar.enemyColor");
    fix(clampColor(p.radar.friendColor), "radar.friendColor");

    fix(clampTo(p.ui.uiScale, 0.5f, 3.0f), "ui.uiScale");
    fix(clampColor(p.ui.windowBg), "ui.windowBg");

    auto fixVk = [&fix](std::uint32_t& vk, std::uint32_t fallback, const char* what) {
        if (vk == 0 || vk > 254) { vk = fallback; fix(true, what); }
    };
    fixVk(p.hot.toggleOverlay, 0x70, "hotkeys.toggleOverlay");
    fixVk(p.hot.toggleEsp,     0x71, "hotkeys.toggleEsp");
    fixVk(p.hot.toggleAim,     0x72, "hotkeys.toggleAim");
    fixVk(p.hot.toggleRadar,   0x73, "hotkeys.toggleRadar");
    fixVk(p.hot.toggleUi,      0x2D, "hotkeys.toggleUi");
    fixVk(p.hot.exitApp,       0x23, "hotkeys.exitApp");

    return report;
}

// ---------------------------------------------------------------------------
// ConfigStore
// ---------------------------------------------------------------------------

ConfigStore::ConfigStore(Logger& log) : ConfigStore(log, roamingRoot()) {}

ConfigStore::ConfigStore(Logger& log, std::filesystem::path profileDirectory)
    : m_log(&log), m_roamingDir(std::move(profileDirectory)) {
    std::error_code ec;
    std::filesystem::create_directories(m_roamingDir, ec);
    if (ec && m_log) {
        m_log->warn("Could not create profiles directory '" + m_roamingDir.string() +
                    "': " + ec.message() + " (using in-memory defaults)");
    }
}

ConfigStore::~ConfigStore() = default;

std::filesystem::path ConfigStore::profilePath(std::string_view name) const {
    std::filesystem::path p = m_roamingDir;

    std::string file = std::filesystem::path(std::string(name)).filename().string();
    while (!file.empty() && (file.back() == '.' || file.back() == ' ')) file.pop_back();
    if (file.empty() || file == "." || file == "..") file = "default";
    if (file.find('.') == std::string::npos) file += ".json";

    p /= file;
    return p;
}

Result<Profile> ConfigStore::load(std::string_view name) {
    const std::filesystem::path file = profilePath(name);

    std::error_code ec;
    if (!std::filesystem::exists(file, ec)) {
        return makeError(ErrorCode::NotFound, "profile not found: " + file.string());
    }

    std::ifstream in(file, std::ios::binary);
    if (!in.is_open()) {
        return makeError(ErrorCode::IoFailure, "cannot open profile: " + file.string());
    }

    json j = json::parse(in, nullptr, /*allow_exceptions=*/false);
    if (j.is_discarded()) {
        return makeError(ErrorCode::ParseFailure, "malformed JSON in: " + file.string());
    }
    if (!j.is_object()) {
        return makeError(ErrorCode::ParseFailure, "profile root is not an object: " + file.string());
    }

    Profile p{};

    if (const auto it = j.find("schemaVersion"); it != j.end() && it->is_number_integer()) {
        p.schemaVersion = static_cast<int>(it->get<std::int64_t>());
    }
    if (const auto it = j.find("name"); it != j.end() && it->is_string()) {
        p.name = it->get<std::string>();
    }

    if (const auto it = j.find("app"); it != j.end() && it->is_object()) {
        const json& a = *it;
        readBool(a, "vsync", p.app.vsync);
        readBool(a, "showProfiler", p.app.showProfiler);
        readInt(a, "targetFps", p.app.targetFps);
        if (const auto t = a.find("theme"); t != a.end() && t->is_string()) {
            p.app.theme = t->get<std::string>();
        }
    }

    if (const auto it = j.find("esp"); it != j.end() && it->is_object()) {
        const json& e = *it;
        readBool(e, "enabled", p.esp.enabled);
        readBool(e, "names", p.esp.names);
        readBool(e, "box", p.esp.box);
        readBool(e, "skeleton", p.esp.skeleton);
        readBool(e, "healthBar", p.esp.healthBar);
        readBool(e, "showDist", p.esp.showDist);
        readFloat(e, "maxDistance", p.esp.maxDistance);
        readColor(e, "boxColor", p.esp.boxColor);
        readColor(e, "nameColor", p.esp.nameColor);
        readColor(e, "boneColor", p.esp.boneColor);
        readColor(e, "healthColor", p.esp.healthColor);
        readColor(e, "distColor", p.esp.distColor);
    }

    if (const auto it = j.find("aim"); it != j.end() && it->is_object()) {
        const json& a = *it;
        readBool(a, "enabled", p.aim.enabled);
        readBool(a, "showFovCircle", p.aim.showFovCircle);
        readFloat(a, "fovPixels", p.aim.fovPixels);
        readFloat(a, "smoothing", p.aim.smoothing);
        readFloat(a, "sensitivity", p.aim.sensitivity);
        readInt(a, "targetBone", p.aim.targetBone);
        readColor(a, "fovColor", p.aim.fovColor);
    }

    if (const auto it = j.find("radar"); it != j.end() && it->is_object()) {
        const json& r = *it;
        readBool(r, "enabled", p.radar.enabled);
        readFloat(r, "range", p.radar.range);
        readFloat(r, "posX", p.radar.posPixels.x);
        readFloat(r, "posY", p.radar.posPixels.y);
        readFloat(r, "radiusPx", p.radar.radiusPx);
        readBool(r, "rotateWithCamera", p.radar.rotateWithCamera);
        readColor(r, "bgColor", p.radar.bgColor);
        readColor(r, "borderColor", p.radar.borderColor);
        readColor(r, "selfColor", p.radar.selfColor);
        readColor(r, "enemyColor", p.radar.enemyColor);
        readColor(r, "friendColor", p.radar.friendColor);
    }

    if (const auto it = j.find("ui"); it != j.end() && it->is_object()) {
        const json& u = *it;
        readBool(u, "showProfiler", p.ui.showProfiler);
        readBool(u, "showLog", p.ui.showLog);
        readFloat(u, "uiScale", p.ui.uiScale);
        readColor(u, "windowBg", p.ui.windowBg);
    }

    if (const auto it = j.find("hotkeys"); it != j.end() && it->is_object()) {
        const json& h = *it;
        readVk(h, "toggleOverlay", p.hot.toggleOverlay);
        readVk(h, "toggleEsp", p.hot.toggleEsp);
        readVk(h, "toggleAim", p.hot.toggleAim);
        readVk(h, "toggleRadar", p.hot.toggleRadar);
        readVk(h, "toggleUi", p.hot.toggleUi);
        readVk(h, "exitApp", p.hot.exitApp);
    }

    if (p.schemaVersion > kProfileSchemaVersion && m_log) {
        m_log->warn("Profile '" + file.string() + "' was written by a newer schema (" +
                    std::to_string(p.schemaVersion) + "); unknown fields are ignored");
    }

    (void)sanitize(p);
    return p;
}

Profile ConfigStore::loadOrDefaults(std::string_view name) {
    Result<Profile> result = load(name);

    if (result) {
        m_active = std::move(*result);
        return m_active;
    }

    if (m_log) {
        if (result.code() == ErrorCode::NotFound) {
            m_log->info("No saved profile '" + std::string(name) + "'; starting from defaults");
        } else {
            m_log->warn("Could not load profile '" + std::string(name) + "' (" +
                        result.error().message + "); starting from defaults");
        }
    }

    m_active = Profile{};
    m_active.name = std::string(name);
    (void)sanitize(m_active);
    return m_active;
}

Status ConfigStore::save(const Profile& p, std::string_view name) {
    const std::filesystem::path file = profilePath(name);

    std::error_code ec;
    std::filesystem::create_directories(file.parent_path(), ec);
    if (ec) {
        return makeError(ErrorCode::IoFailure,
                         "cannot create profile directory: " + ec.message());
    }

    json j;
    j["schemaVersion"] = kProfileSchemaVersion;
    j["name"] = p.name.empty() ? std::string(name) : p.name;

    j["app"]["vsync"]        = p.app.vsync;
    j["app"]["showProfiler"] = p.app.showProfiler;
    j["app"]["targetFps"]    = p.app.targetFps;
    j["app"]["theme"]        = p.app.theme;

    j["esp"]["enabled"]     = p.esp.enabled;
    j["esp"]["names"]       = p.esp.names;
    j["esp"]["box"]         = p.esp.box;
    j["esp"]["skeleton"]    = p.esp.skeleton;
    j["esp"]["healthBar"]   = p.esp.healthBar;
    j["esp"]["showDist"]    = p.esp.showDist;
    j["esp"]["maxDistance"] = p.esp.maxDistance;
    j["esp"]["boxColor"]    = writeColor(p.esp.boxColor);
    j["esp"]["nameColor"]   = writeColor(p.esp.nameColor);
    j["esp"]["boneColor"]   = writeColor(p.esp.boneColor);
    j["esp"]["healthColor"] = writeColor(p.esp.healthColor);
    j["esp"]["distColor"]   = writeColor(p.esp.distColor);

    j["aim"]["enabled"]       = p.aim.enabled;
    j["aim"]["showFovCircle"] = p.aim.showFovCircle;
    j["aim"]["fovPixels"]     = p.aim.fovPixels;
    j["aim"]["smoothing"]     = p.aim.smoothing;
    j["aim"]["sensitivity"]   = p.aim.sensitivity;
    j["aim"]["targetBone"]    = p.aim.targetBone;
    j["aim"]["fovColor"]      = writeColor(p.aim.fovColor);

    j["radar"]["enabled"]          = p.radar.enabled;
    j["radar"]["range"]            = p.radar.range;
    j["radar"]["posX"]             = p.radar.posPixels.x;
    j["radar"]["posY"]             = p.radar.posPixels.y;
    j["radar"]["radiusPx"]         = p.radar.radiusPx;
    j["radar"]["rotateWithCamera"] = p.radar.rotateWithCamera;
    j["radar"]["bgColor"]          = writeColor(p.radar.bgColor);
    j["radar"]["borderColor"]      = writeColor(p.radar.borderColor);
    j["radar"]["selfColor"]        = writeColor(p.radar.selfColor);
    j["radar"]["enemyColor"]       = writeColor(p.radar.enemyColor);
    j["radar"]["friendColor"]      = writeColor(p.radar.friendColor);

    j["ui"]["showProfiler"] = p.ui.showProfiler;
    j["ui"]["showLog"]      = p.ui.showLog;
    j["ui"]["uiScale"]      = p.ui.uiScale;
    j["ui"]["windowBg"]     = writeColor(p.ui.windowBg);

    j["hotkeys"]["toggleOverlay"] = p.hot.toggleOverlay;
    j["hotkeys"]["toggleEsp"]     = p.hot.toggleEsp;
    j["hotkeys"]["toggleAim"]     = p.hot.toggleAim;
    j["hotkeys"]["toggleRadar"]   = p.hot.toggleRadar;
    j["hotkeys"]["toggleUi"]      = p.hot.toggleUi;
    j["hotkeys"]["exitApp"]       = p.hot.exitApp;

    const std::string text = j.dump(2);

    std::filesystem::path temp = file;
    temp += ".tmp";

    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out.is_open()) {
            return makeError(ErrorCode::IoFailure, "cannot open profile for writing: " + temp.string());
        }
        out << text;
        if (!out.good()) {
            out.close();
            std::filesystem::remove(temp, ec);
            return makeError(ErrorCode::IoFailure, "failed writing profile: " + temp.string());
        }
    }

    std::filesystem::rename(temp, file, ec);
    if (ec) {
        // Some Windows configurations refuse to replace in one step.
        std::error_code removeEc;
        std::filesystem::remove(file, removeEc);
        ec.clear();
        std::filesystem::rename(temp, file, ec);
        if (ec) {
            std::filesystem::remove(temp, removeEc);
            return makeError(ErrorCode::IoFailure,
                             "cannot commit profile '" + file.string() + "': " + ec.message());
        }
    }

    return Status::ok();
}

Status ConfigStore::reloadActive(const std::string& name) {
    Result<Profile> result = load(name);
    if (!result) {
        if (m_log) m_log->warn("Reload failed: " + result.error().message);
        return Status(result.error());
    }
    m_active = std::move(*result);
    return Status::ok();
}

} // namespace krk::core
