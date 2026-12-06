#pragma once
//
// platform/SystemInfo.h
//
// Cheap CPU% / RAM usage from PDH / GlobalMemoryStatusEx. Refreshed once
// per second, not per frame — the profiler panel samples on demand.
//

#include <cstdint>
#include <string>

namespace krk::core { class Logger; }

namespace krk::platform {

struct CpuSample {
    double usagePercent = 0.0;
    int    logicalCores = 0;
    std::string name;
};

struct MemSample {
    std::uint64_t physicalTotalBytes = 0;
    std::uint64_t physicalAvailBytes = 0;
    double        usagePercent       = 0.0;
};

class SystemInfo {
public:
    bool init(core::Logger& log) noexcept;
    void shutdown() noexcept;

    // Returns the freshly gathered sample. Walks PDH counters and the
    // MEMORYSTATUSEX struct; do not call more than a few times per second.
    CpuSample refreshCpu() noexcept;
    MemSample refreshMem() noexcept;

private:
    void* m_pdhQuery   = nullptr; // PDH_HQUERY, kept void* to avoid leaking pdh.h here.
    void* m_cpuCounter = nullptr; // PDH_HCOUNTER
    bool  m_cpuReady   = false;
};

} // namespace krk::platform
