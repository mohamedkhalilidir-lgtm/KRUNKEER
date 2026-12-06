#pragma once
//
// core/Logger.h
//
// RAII wrapper around a spdlog logger. Owned by core::App and injected into
// every module that needs to report; there is no process-wide singleton and
// no mutable global state.
//
// A default-constructed Logger is silent (null sink), which keeps unit tests
// and library consumers from requiring a console or a log file.
//

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

namespace spdlog { class logger; }

namespace krk::core {

struct LoggerOptions {
    std::string           name    = "krunkeer";
    std::string           level   = "info";
    bool                  console = true;
    std::filesystem::path filePath{}; // empty => no file sink
};

class Logger {
public:
    explicit Logger(LoggerOptions opts = {});
    ~Logger();

    Logger(Logger&&) noexcept;
    Logger& operator=(Logger&&) noexcept;

    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    void setLevel(std::string_view level) noexcept;
    void setPattern(std::string_view pattern);
    void flush() noexcept;

    void debug(std::string_view message) noexcept;
    void info(std::string_view message) noexcept;
    void warn(std::string_view message) noexcept;
    void error(std::string_view message) noexcept;

    bool valid() const noexcept { return m_impl != nullptr; }
    std::shared_ptr<spdlog::logger> handle() const noexcept { return m_impl; }

private:
    std::shared_ptr<spdlog::logger> m_impl;
};

} // namespace krk::core
