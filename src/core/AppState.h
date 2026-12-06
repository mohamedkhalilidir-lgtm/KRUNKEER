#pragma once
//
// core/AppState.h
//
// Explicit lifecycle states. App only ever moves forward through these;
// every transition is validated so a double-init or a use-after-shutdown
// surfaces as an error instead of undefined behaviour.
//

#include <cstdint>

namespace krk::core {

enum class AppState : std::uint8_t {
    Created = 0,
    Initializing,
    Initialized,
    Running,
    ShuttingDown,
    Shutdown,
    Failed,
};

inline const char* toString(AppState state) noexcept {
    switch (state) {
    case AppState::Created:      return "created";
    case AppState::Initializing: return "initializing";
    case AppState::Initialized:  return "initialized";
    case AppState::Running:      return "running";
    case AppState::ShuttingDown: return "shutting-down";
    case AppState::Shutdown:     return "shutdown";
    case AppState::Failed:       return "failed";
    }
    return "unknown";
}

// True once the object is no longer usable for new work.
inline bool isTerminal(AppState state) noexcept {
    return state == AppState::Shutdown || state == AppState::Failed;
}

// True when modules may be initialized (i.e. before the first transition).
inline bool acceptsModules(AppState state) noexcept {
    return state == AppState::Created;
}

} // namespace krk::core
