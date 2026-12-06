#pragma once
//
// core/Module.h
//
// Subsystem contract. Modules are owned centrally by core::App, initialized
// in registration order and shut down in reverse. initialize() returns a
// Status instead of throwing; shutdown() is noexcept and must be idempotent
// because the registry calls it during rollback as well as teardown.
//

#include "core/Error.h"

#include <string_view>

namespace krk::core {

class App;
class Logger;

// Everything a module may reach. Passed by reference for the duration of
// initialize() only; modules that need long-lived access store a reference
// to their concrete dependency, not to the context.
struct ModuleContext {
    App&    app;
    Logger& log;
};

class IModule {
public:
    virtual ~IModule() = default;

    virtual std::string_view name() const noexcept = 0;

    // Return Status{} on success. On failure the registry unwinds every
    // module that already initialized successfully.
    virtual Status initialize(ModuleContext& context) = 0;

    // Release resources. Called at most once by the registry.
    virtual void shutdown() noexcept = 0;
};

} // namespace krk::core
