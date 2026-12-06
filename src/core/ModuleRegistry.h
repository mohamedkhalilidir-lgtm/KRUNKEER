#pragma once
//
// core/ModuleRegistry.h
//
// Ordered, exception-free module container. Kept separate from App so the
// ordering/rollback rules can be tested without a window, a device, or a
// profile directory.
//

#include "core/Module.h"

#include <cstddef>
#include <memory>
#include <string_view>
#include <vector>

namespace krk::core {

class ModuleRegistry {
public:
    ModuleRegistry() = default;
    ~ModuleRegistry();

    ModuleRegistry(ModuleRegistry&&) noexcept;
    ModuleRegistry& operator=(ModuleRegistry&&) noexcept;

    ModuleRegistry(const ModuleRegistry&) = delete;
    ModuleRegistry& operator=(const ModuleRegistry&) = delete;

    // Registration is only legal before initializeAll(). Names must be
    // unique and non-empty.
    Status add(std::unique_ptr<IModule> module);

    // Initializes every registered module in order. On the first failure,
    // already-initialized modules are shut down in reverse order and the
    // error is returned. Calling twice is an error.
    Status initializeAll(ModuleContext& context);

    // Shuts down initialized modules in reverse order. Safe to call when
    // nothing initialized, and safe to call twice.
    void shutdownAll() noexcept;

    std::size_t size() const noexcept { return m_modules.size(); }
    std::size_t initializedCount() const noexcept { return m_initialized.size(); }
    bool        initialized() const noexcept { return m_ran; }

private:
    std::vector<std::unique_ptr<IModule>> m_modules;
    std::vector<IModule*>                 m_initialized; // init order
    bool                                  m_ran = false;
};

} // namespace krk::core
