#include "platform/SystemInfo.h"
#include "core/Logger.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <Pdh.h>
#include <string>

#pragma comment(lib, "Pdh.lib")

namespace krk::platform {

bool SystemInfo::init(core::Logger& log) noexcept {
    PDH_HQUERY q = nullptr;
    PDH_STATUS s = PdhOpenQueryW(nullptr, 0, &q);
    if (s != ERROR_SUCCESS) {
        log.warn("PdhOpenQueryW failed; profiler will show no CPU%.");
        m_pdhQuery = nullptr;
        m_cpuCounter = nullptr;
        return false;
    }
    PDH_HCOUNTER c = nullptr;
    s = PdhAddCounterW(q, L"\\Processor(_Total)\\% Processor Time", 0, &c);
    if (s != ERROR_SUCCESS) {
        log.warn(std::string("PdhAddCounterW failed: ") + std::to_string(static_cast<long>(s)));
        PdhCloseQuery(q);
        m_pdhQuery = nullptr;
        m_cpuCounter = nullptr;
        return false;
    }
    PdhCollectQueryData(q); // prime first sample so a follow-up call has history
    m_pdhQuery   = static_cast<void*>(q);
    m_cpuCounter = static_cast<void*>(c);
    m_cpuReady   = true;
    return true;
}

void SystemInfo::shutdown() noexcept {
    if (m_pdhQuery) {
        PdhCloseQuery(static_cast<PDH_HQUERY>(m_pdhQuery));
        m_pdhQuery = nullptr;
    }
    m_cpuCounter = nullptr;
    m_cpuReady = false;
}

CpuSample SystemInfo::refreshCpu() noexcept {
    CpuSample out{};
    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    out.logicalCores = static_cast<int>(si.dwNumberOfProcessors);

    if (!m_cpuReady || m_pdhQuery == nullptr || m_cpuCounter == nullptr) {
        return out;
    }
    PDH_STATUS s = PdhCollectQueryData(static_cast<PDH_HQUERY>(m_pdhQuery));
    if (s != ERROR_SUCCESS) return out;
    PDH_FMT_COUNTERVALUE v{};
    s = PdhGetFormattedCounterValue(
        static_cast<PDH_HCOUNTER>(m_cpuCounter),
        PDH_FMT_DOUBLE, nullptr, &v);
    if (s == ERROR_SUCCESS) out.usagePercent = v.doubleValue;
    out.name = "CPU";
    return out;
}

MemSample SystemInfo::refreshMem() noexcept {
    MemSample out{};
    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) {
        out.physicalTotalBytes = ms.ullTotalPhys;
        out.physicalAvailBytes = ms.ullAvailPhys;
        out.usagePercent = 100.0 * static_cast<double>(ms.ullTotalPhys - ms.ullAvailPhys)
            / static_cast<double>(ms.ullTotalPhys ? ms.ullTotalPhys : 1);
    }
    return out;
}

} // namespace krk::platform
