#include "core/ModuleRegistry.h"
#include "core/Logger.h"

#include <utility>

namespace krk::core {

ModuleRegistry::~ModuleRegistry() {
    shutdownAll();
}

ModuleRegistry::ModuleRegistry(ModuleRegistry&&) noexcept = default;
ModuleRegistry& ModuleRegistry::operator=(ModuleRegistry&&) noexcept = default;

Status ModuleRegistry::add(std::unique_ptr<IModule> module) {
    if (m_ran) {
        return Status(ErrorCode::InvalidState,
                      "cannot register a module after initializeAll()");
    }
    if (!module) {
        return Status(ErrorCode::InvalidArgument, "module is null");
    }
    const std::string_view incoming = module->name();
    if (incoming.empty()) {
        return Status(ErrorCode::InvalidArgument, "module name is empty");
    }
    for (const auto& existing : m_modules) {
        if (existing->name() == incoming) {
            return Status(ErrorCode::InvalidArgument,
                          "duplicate module name: " + std::string(incoming));
        }
    }
    m_modules.push_back(std::move(module));
    return Status::ok();
}

Status ModuleRegistry::initializeAll(ModuleContext& context) {
    if (m_ran) {
        return Status(ErrorCode::AlreadyInitialized,
                      "module registry already initialized");
    }
    m_ran = true;

    for (auto& module : m_modules) {
        Status status = module->initialize(context);
        if (!status) {
            context.log.error("Module '" + std::string(module->name()) +
                              "' failed to initialize: " + status.error().message);
            // Unwind in reverse; the failing module never entered m_initialized.
            for (auto it = m_initialized.rbegin(); it != m_initialized.rend(); ++it) {
                (*it)->shutdown();
            }
            m_initialized.clear();
            return status;
        }
        m_initialized.push_back(module.get());
        context.log.info("Module '" + std::string(module->name()) + "' initialized");
    }

    return Status::ok();
}

void ModuleRegistry::shutdownAll() noexcept {
    for (auto it = m_initialized.rbegin(); it != m_initialized.rend(); ++it) {
        (*it)->shutdown();
    }
    m_initialized.clear();
}

} // namespace krk::core
