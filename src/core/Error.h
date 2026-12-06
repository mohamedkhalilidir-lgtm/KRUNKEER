#pragma once
//
// core/Error.h
//
// Explicit error propagation for the core layer. No exceptions escape a
// subsystem boundary: failures travel as values through Status / Result<T>.
//
//   Status s = cfg.save(profile, "default");
//   if (!s) log.error(s.error().message);
//
//   Result<Profile> r = cfg.load("default");
//   if (r) use(*r);
//

#include <cstdint>
#include <string>
#include <utility>
#include <variant>

namespace krk::core {

enum class ErrorCode : std::uint8_t {
    None = 0,
    InvalidArgument,
    NotFound,
    IoFailure,
    ParseFailure,
    ValidationFailure,
    InvalidState,
    AlreadyInitialized,
    NotInitialized,
    ModuleFailure,
    Unsupported,
    Unknown,
};

struct Error {
    ErrorCode   code = ErrorCode::Unknown;
    std::string message;

    constexpr bool ok() const noexcept { return code == ErrorCode::None; }
};

inline Error makeError(ErrorCode code, std::string message) {
    return Error{ code, std::move(message) };
}

inline const char* toString(ErrorCode code) noexcept {
    switch (code) {
    case ErrorCode::None:              return "none";
    case ErrorCode::InvalidArgument:   return "invalid-argument";
    case ErrorCode::NotFound:          return "not-found";
    case ErrorCode::IoFailure:         return "io-failure";
    case ErrorCode::ParseFailure:      return "parse-failure";
    case ErrorCode::ValidationFailure: return "validation-failure";
    case ErrorCode::InvalidState:      return "invalid-state";
    case ErrorCode::AlreadyInitialized:return "already-initialized";
    case ErrorCode::NotInitialized:    return "not-initialized";
    case ErrorCode::ModuleFailure:     return "module-failure";
    case ErrorCode::Unsupported:       return "unsupported";
    case ErrorCode::Unknown:           return "unknown";
    }
    return "unknown";
}

// Status: a Result with no payload. Default-constructed == success.
class Status {
public:
    Status() = default;
    Status(Error e) : m_error(std::move(e)) {}          // NOLINT: implicit by design
    Status(ErrorCode code, std::string message)
        : m_error(makeError(code, std::move(message))) {}

    static Status ok() noexcept { return Status{}; }

    bool hasValue() const noexcept { return m_error.ok(); }
    explicit operator bool() const noexcept { return hasValue(); }

    const Error& error() const noexcept { return m_error; }
    ErrorCode    code() const noexcept { return m_error.code; }

private:
    Error m_error{ ErrorCode::None, {} };
};

template <class T>
class Result {
public:
    Result(T value) : m_value(std::move(value)) {}      // NOLINT: implicit by design
    Result(Error e) : m_value(std::move(e)) {}          // NOLINT: implicit by design

    bool hasValue() const noexcept { return std::holds_alternative<T>(m_value); }
    explicit operator bool() const noexcept { return hasValue(); }

    T&       value() &       { return std::get<T>(m_value); }
    const T& value() const&  { return std::get<T>(m_value); }
    T&&      value() &&      { return std::get<T>(std::move(m_value)); }
    T        valueOr(T fallback) const { return hasValue() ? std::get<T>(m_value) : std::move(fallback); }

    T&       operator*() &      { return std::get<T>(m_value); }
    const T& operator*() const& { return std::get<T>(m_value); }
    T*       operator->()       { return &std::get<T>(m_value); }
    const T* operator->() const { return &std::get<T>(m_value); }

    const Error& error() const noexcept { return std::get<Error>(m_value); }
    ErrorCode    code() const noexcept { return error().code; }

private:
    std::variant<T, Error> m_value;
};

} // namespace krk::core
