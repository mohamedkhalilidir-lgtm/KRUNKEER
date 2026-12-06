#include "core/Logger.h"

#include <spdlog/spdlog.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/null_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>

#include <exception>
#include <filesystem>
#include <utility>
#include <vector>

namespace krk::core {
namespace {

spdlog::level::level_enum parseLevel(std::string_view level) noexcept {
    try {
        return spdlog::level::from_str(std::string(level));
    } catch (...) {
        return spdlog::level::info;
    }
}

} // namespace

Logger::Logger(LoggerOptions opts) {
    std::vector<spdlog::sink_ptr> sinks;

    if (opts.console) {
        try {
            sinks.push_back(std::make_shared<spdlog::sinks::stdout_color_sink_mt>());
        } catch (const std::exception&) {
            // Console unavailable (redirected stdio); fall through.
        }
    }

    if (!opts.filePath.empty()) {
        try {
            // basic_file_sink does not create parents; a missing directory is
            // the most common reason a log silently never appears.
            std::error_code ec;
            const auto parent = opts.filePath.parent_path();
            if (!parent.empty()) std::filesystem::create_directories(parent, ec);
            sinks.push_back(std::make_shared<spdlog::sinks::basic_file_sink_mt>(
                opts.filePath.string(), true));
        } catch (const std::exception&) {
            // Unwritable path is not fatal: logging must never abort startup.
        }
    }

    if (sinks.empty()) {
        sinks.push_back(std::make_shared<spdlog::sinks::null_sink_mt>());
    }

    m_impl = std::make_shared<spdlog::logger>(
        opts.name.empty() ? "krunkeer" : opts.name, sinks.begin(), sinks.end());
    m_impl->set_level(parseLevel(opts.level));
    m_impl->set_pattern("[%H:%M:%S.%e] [%n] [%^%l%$] %v");
    // Flush eagerly: a GUI process that crashes must leave a usable trail,
    // and at these volumes the syscall cost is irrelevant.
    m_impl->flush_on(m_impl->level());
}

Logger::~Logger() {
    if (m_impl) {
        try { m_impl->flush(); } catch (...) {}
        m_impl.reset();
    }
}

Logger::Logger(Logger&&) noexcept = default;
Logger& Logger::operator=(Logger&&) noexcept = default;

void Logger::setLevel(std::string_view level) noexcept {
    if (!m_impl) return;
    m_impl->set_level(parseLevel(level));
}

void Logger::setPattern(std::string_view pattern) {
    if (!m_impl) return;
    m_impl->set_pattern(std::string(pattern));
}

void Logger::flush() noexcept {
    if (!m_impl) return;
    try { m_impl->flush(); } catch (...) {}
}

namespace {

void emit(const std::shared_ptr<spdlog::logger>& logger,
          spdlog::level::level_enum level,
          std::string_view message) noexcept {
    if (!logger || message.empty()) return;
    try {
        logger->log(level, spdlog::string_view_t(message.data(), message.size()));
    } catch (...) {
        // A failing sink must not take down the frame loop.
    }
}

} // namespace

void Logger::debug(std::string_view message) noexcept { emit(m_impl, spdlog::level::debug, message); }
void Logger::info(std::string_view message) noexcept  { emit(m_impl, spdlog::level::info,  message); }
void Logger::warn(std::string_view message) noexcept  { emit(m_impl, spdlog::level::warn,  message); }
void Logger::error(std::string_view message) noexcept { emit(m_impl, spdlog::level::err,   message); }

} // namespace krk::core
