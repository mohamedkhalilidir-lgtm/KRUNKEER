#pragma once
//
// core/Time.h
//
// Light monotonic clock + frame-time ringbuffer for FPS / frame stats.
//

#include <array>
#include <cstddef>
#include <chrono>
#include <cstdint>

namespace krk::core {

class Clock {
public:
    using Tp = std::chrono::steady_clock::time_point;

    void Reset() noexcept { m_start = Now(); }
    double SecondsSinceStart() const noexcept { return Seconds(Now() - m_start); }
    double SecondsSince(Tp t) const noexcept { return Seconds(Now() - t); }

    static Tp Now() noexcept { return std::chrono::steady_clock::now(); }
    static double Seconds(std::chrono::steady_clock::duration d) noexcept {
        return std::chrono::duration<double>(d).count();
    }

private:
    Tp m_start = Now();
};

class FrameStats {
public:
    static constexpr std::size_t kHistory = 240; // ~4 seconds at 60Hz

    void Begin() noexcept { m_frameStart = Clock::Now(); }
    void End() noexcept {
        const double dt = Clock::Seconds(Clock::Now() - m_frameStart);
        if (dt <= 0.0) return;
        m_history[m_idx] = dt;
        m_idx = (m_idx + 1) % kHistory;
        if (m_count < kHistory) ++m_count;
    }

    double AverageFrameMs() const noexcept {
        if (m_count == 0) return 0.0;
        double sum = 0.0;
        for (std::size_t i = 0; i < m_count; ++i) sum += m_history[i];
        return (sum / static_cast<double>(m_count)) * 1000.0;
    }

    double Fps() const noexcept {
        double avg = AverageFrameMs();
        return avg > 0.0 ? 1000.0 / avg : 0.0;
    }

    double MaxFrameMs() const noexcept {
        if (m_count == 0) return 0.0;
        double m = 0.0;
        for (std::size_t i = 0; i < m_count; ++i) {
            if (m_history[i] * 1000.0 > m) m = m_history[i] * 1000.0;
        }
        return m;
    }

    std::size_t Count() const noexcept { return m_count; }

private:
    Clock::Tp m_frameStart{};
    std::array<double, kHistory> m_history{};
    std::size_t m_idx = 0;
    std::size_t m_count = 0;
};

} // namespace krk::core
