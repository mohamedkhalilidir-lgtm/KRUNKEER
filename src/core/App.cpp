#include "core/App.h"

#include <utility>

namespace krk::core {

App::App(Options options)
    : m_logger(std::move(options.logger)),
      m_profileDir(std::move(options.profileDirectory)),
      m_activeName(options.activeProfile.empty() ? std::string{ "default" }
                                                 : std::move(options.activeProfile)) {}

App::~App() {
    shutdown();
}

Status App::addModule(std::unique_ptr<IModule> module) {
    if (!acceptsModules(m_state)) {
        return Status(ErrorCode::InvalidState,
                      "modules cannot be registered in state '" +
                          std::string(toString(m_state)) + "'");
    }
    return m_modules.add(std::move(module));
}

Status App::initialize() {
    if (m_state != AppState::Created) {
        return Status(ErrorCode::AlreadyInitialized,
                      "App::initialize() called in state '" +
                          std::string(toString(m_state)) + "'");
    }
    m_state = AppState::Initializing;
    m_logger.info("KRUNKEER core starting");

    // Configuration is constructed first: every other subsystem reads it.
    if (m_profileDir.empty()) {
        m_config = std::make_unique<ConfigStore>(m_logger);
    } else {
        m_config = std::make_unique<ConfigStore>(m_logger, m_profileDir);
    }

    // loadOrDefaults never fails; it logs and falls back to defaults.
    (void)m_config->loadOrDefaults(m_activeName);
    const SanitizeReport report = sanitize(m_config->mutableActive());
    if (report.fixes > 0) {
        std::string joined;
        for (std::size_t i = 0; i < report.notes.size(); ++i) {
            if (i != 0) joined += ", ";
            joined += report.notes[i];
        }
        m_logger.warn("Repaired " + std::to_string(report.fixes) +
                      " out-of-range configuration value(s): " + joined);
    }

    ModuleContext context{ *this, m_logger };
    const Status status = m_modules.initializeAll(context);
    if (!status) {
        m_logger.error("Core initialization failed: " + status.error().message);
        m_state = AppState::Failed;
        return status;
    }

    m_state = AppState::Initialized;
    m_logger.info("KRUNKEER core ready (" + std::to_string(m_modules.size()) +
                  " module(s), profile '" + m_activeName + "')");
    return Status::ok();
}

void App::shutdown() noexcept {
    if (m_state == AppState::Shutdown || m_state == AppState::ShuttingDown) {
        return;
    }
    const AppState previous = m_state;
    m_state = AppState::ShuttingDown;

    m_modules.shutdownAll();

    if (m_config) {
        const Status status = m_config->save(m_config->active(), m_activeName);
        if (!status) {
            m_logger.error("Failed to persist profile '" + m_activeName + "': " +
                           status.error().message);
        }
    }

    if (previous != AppState::Failed) {
        m_logger.info("KRUNKEER core stopped");
    }
    m_logger.flush();
    m_state = AppState::Shutdown;
}

void App::markRunning() noexcept {
    if (m_state == AppState::Initialized) {
        m_state = AppState::Running;
    }
}

} // namespace krk::core
