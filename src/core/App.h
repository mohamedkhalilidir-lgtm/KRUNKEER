#pragma once
//
// core/App.h
//
// Composition root for the core layer. Owns the logger, the configuration
// store, the frame clock, and the module registry; exposes them by
// reference so nothing downstream reaches for a global.
//
// Lifecycle:
//   Created --initialize()--> Initialized --markRunning()--> Running
//   any ----shutdown()-----> Shutdown      (failure during init => Failed)
//

#include "core/AppState.h"
#include "core/Config.h"
#include "core/Logger.h"
#include "core/Module.h"
#include "core/ModuleRegistry.h"
#include "core/Time.h"

#include <filesystem>
#include <memory>
#include <string>
#include <utility>

namespace krk::core {

class App {
public:
    struct Options {
        LoggerOptions         logger{};
        std::filesystem::path profileDirectory{};      // empty => %APPDATA%
        std::string           activeProfile = "default";
    };

    explicit App(Options options = {});
    ~App();

    App(const App&) = delete;
    App& operator=(const App&) = delete;
    App(App&&) = delete;
    App& operator=(App&&) = delete;

    // Modules must be registered before initialize().
    Status addModule(std::unique_ptr<IModule> module);

    // Loads the active profile (defaults on any failure), then initializes
    // modules in registration order. On failure, already-initialized
    // modules are unwound and the state becomes Failed.
    Status initialize();

    // Shuts modules down in reverse order, then persists the active
    // profile. Idempotent; safe to call from the destructor.
    void shutdown() noexcept;

    void markRunning() noexcept;

    AppState    state() const noexcept { return m_state; }
    Logger&     logger() noexcept { return m_logger; }
    ConfigStore& config() noexcept { return *m_config; }
    const ConfigStore& config() const noexcept { return *m_config; }
    Profile&    profile() noexcept { return m_config->mutableActive(); }
    Clock&      clock() noexcept { return m_clock; }
    FrameStats& frames() noexcept { return m_frames; }

    void setActiveProfileName(std::string name) { m_activeName = std::move(name); }
    const std::string& activeProfileName() const noexcept { return m_activeName; }

    void beginFrame() noexcept { m_frames.Begin(); }
    void endFrame() noexcept   { m_frames.End(); }

private:
    Logger         m_logger;
    ModuleRegistry m_modules;
    std::unique_ptr<ConfigStore> m_config;
    Clock          m_clock;
    FrameStats     m_frames;
    std::filesystem::path m_profileDir;
    std::string    m_activeName = "default";
    AppState       m_state = AppState::Created;
};

} // namespace krk::core
