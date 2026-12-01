#include <chrono>
#include <cmath>
#include <iostream>
#include <limits>
#include <optional>

#include "monitoring/CpuUsage.h"
#include "monitoring/GpuUsage.h"
#include "monitoring/MemoryUsage.h"
#include "monitoring/NetworkRate.h"

namespace {
    struct CpuUsageTestCase {
        const char* name;
        CpuTimes previous;
        CpuTimes current;
        std::optional<double> expected;
    };

    bool testCpuUsage(const CpuUsageTestCase& testCase) {
        const auto actual = calculateCpuUsage(testCase.previous, testCase.current);

        if (!testCase.expected) {
            if (!actual) {
                return true;
            }
            std::cerr << "FAIL: " << testCase.name << ": expected nullopt, got " << *actual << "\n";
            return false;
        }

        if (!actual) {
            std::cerr << "FAIL: " << testCase.name << ": expected " << *testCase.expected << ", got nullopt\n";
            return false;
        }

        constexpr double tolerance = 1e-6;
        if (!std::isfinite(*actual) ||
                std::abs(*actual - *testCase.expected) > tolerance) {
            std::cerr << "FAIL: " << testCase.name << ": expected " << *testCase.expected << ", got " << *actual << "\n";
            return false;
        }

        return true;
    }

    constexpr CpuUsageTestCase cpuUsageCases[] = {
        {"75% load", {100, 200, 300}, {125, 280, 320}, 75.0},
        {"Fully idle", {100, 200, 300}, {200, 300, 300}, 0.0},
        {"Fully busy", {100, 200, 300}, {100, 280, 320}, 100.0},
        {"Zero interval", {100, 200, 300}, {100, 200, 300}, std::nullopt},
        {"Decreasing idle", {100, 200, 300}, {99, 280, 320}, std::nullopt},
        {"Decreasing kernel", {100, 200, 300}, {125, 199, 320}, std::nullopt},
        {"Decreasing user", {100, 200, 300}, {125, 280, 299}, std::nullopt},
        {"Invalid idle delta", {100, 200, 300}, {400, 300, 400}, std::nullopt},
        {"Idle delta exceeds kernel delta", {100, 200, 300}, {160, 250, 400}, std::nullopt},
        {"Total delta overflows", {}, {0, std::numeric_limits<std::uint64_t>::max(), 2}, std::nullopt},
        {"Unchanged user", {100, 200, 300}, {125, 300, 300}, 75.0},
        {"Fractional load", {100, 200, 300}, {102, 202, 301}, 100.0 / 3.0},
    };
}

namespace {
    bool testGpuUsage() {
        constexpr GpuEngineUsage activeEngines[] = {
            {L"pid_1_luid_0x0_0x1_phys_0_eng_0_engtype_3D", 25.0},
            {L"pid_2_luid_0x0_0x1_phys_0_eng_0_engtype_3D", 30.0},
            {L"pid_3_luid_0x0_0x1_phys_0_eng_1_engtype_3D", 45.0},
            {L"pid_4_luid_0x0_0x1_phys_1_eng_0_engtype_3D", 40.0},
            {L"pid_5_luid_0xFEDCBA98_0x2_phys_0_eng_0_engtype_3D", 40.0},
        };
        constexpr GpuEngineUsage saturatedEngine[] = {
            {L"pid_1_luid_0x0_0x1_phys_0_eng_0_engtype_3D", 60.0},
            {L"pid_2_luid_0x0_0x1_phys_0_eng_0_engtype_3D", 42.0},
        };
        constexpr GpuEngineUsage invalidEngines[] = {
            {L"pid_1_luid_0x0_0x1_phys_0_eng_0_engtype_3D", -1.0},
            {L"pid_2_luid_0x0_0x1_phys_0_eng_0_engtype_3D", std::numeric_limits<double>::quiet_NaN()},
            {L"_Total", 100.0},
        };
        constexpr GpuEngineUsage idleEngine[] = {{L"pid_1_luid_0x0_0x1_phys_0_eng_0_engtype_3D", 0.0}};

        if (calculateGpuUsage(activeEngines) == GpuUsage{55.0, GpuAdapterId{0, 1}}
                && calculateGpuUsage(std::span{activeEngines}.last<1>())
                    == GpuUsage{40.0, GpuAdapterId{0xFEDCBA98, 2}}
                && calculateGpuUsage(saturatedEngine) == GpuUsage{100.0, GpuAdapterId{0, 1}}
                && calculateGpuUsage(idleEngine) == GpuUsage{0.0, GpuAdapterId{0, 1}}
                && !calculateGpuUsage(invalidEngines)
                && !calculateGpuUsage({})) {
            return true;
        }

        std::cerr << "FAIL: GPU engine aggregation\n";
        return false;
    }
}

namespace {
    struct MemoryUsageTestCase {
        const char* name;
        MemoryInfo memoryInfo;
        std::optional<MemoryUsage> expected;
    };

    std::ostream& operator<<(std::ostream& os, const MemoryUsage& usage) {
        return os << "{usedBytes: " << usage.usedBytes << ", usagePercent: " << usage.usagePercent << "}";
    }

    bool testMemoryUsage(const MemoryUsageTestCase& testCase) {
        const auto actual = calculateMemoryUsage(testCase.memoryInfo);

        if (!testCase.expected) {
            if (!actual) {
                return true;
            }
            std::cerr << "FAIL: " << testCase.name << ": expected nullopt, got " << *actual << "\n";
            return false;
        }

        if (!actual) {
            std::cerr << "FAIL: " << testCase.name << ": expected " << *testCase.expected << ", got nullopt\n";
            return false;
        }

        constexpr double tolerance = 1e-6;
        if (!std::isfinite(actual->usagePercent) ||
                std::abs(actual->usagePercent - testCase.expected->usagePercent) > tolerance ||
                actual->usedBytes != testCase.expected->usedBytes) {
            std::cerr << "FAIL: " << testCase.name << ": expected " << *testCase.expected << ", got " <<
                *actual << "\n";
            return false;
        }

        return true;
    }

    constexpr MemoryUsageTestCase memoryUsageCases[] = {
        {"75% load", {1000, 250}, MemoryUsage{750, 75.0}},
        {"Zero load", {1000, 1000}, MemoryUsage{0, 0.0}},
        {"Fully loaded", {1000, 0}, MemoryUsage{1000, 100.0}},
        {"Zero total", {0, 0}, std::nullopt},
        {"Invalid available", {1000, 2000}, std::nullopt},
        {"Floating percent", {300, 100}, MemoryUsage{200, 200.0 / 3.0}}
    };
}

namespace {
    using namespace std::chrono_literals;

    struct NetworkRateTestCase {
        const char* name;
        NetworkInterfaceCounters previous;
        NetworkInterfaceCounters current;
        std::chrono::steady_clock::duration elapsed;
        std::optional<NetworkRate> expected;
    };

    bool testNetworkRate(const NetworkRateTestCase& testCase) {
        const auto actual = calculateNetworkRate(testCase.previous, testCase.current, testCase.elapsed);

        if (!testCase.expected) {
            if (!actual) {
                return true;
            }
            std::cerr << "FAIL: " << testCase.name << ": expected nullopt\n";
            return false;
        }

        if (!actual) {
            std::cerr << "FAIL: " << testCase.name << ": expected a rate, got nullopt\n";
            return false;
        }

        if (actual->receivedBytesPerSecond != testCase.expected->receivedBytesPerSecond
            || actual->sentBytesPerSecond != testCase.expected->sentBytesPerSecond) {
            std::cerr << "FAIL: " << testCase.name
                << ": expected " << testCase.expected->receivedBytesPerSecond
                << " received and " << testCase.expected->sentBytesPerSecond << " sent B/s, got "
                << actual->receivedBytesPerSecond << " received and "
                << actual->sentBytesPerSecond << " sent B/s\n";
            return false;
        }

        return true;
    }

    const NetworkRateTestCase networkRateCases[] = {
        {"Traffic over half a second", {1, L"Ethernet", 100, 400}, {1, L"Ethernet", 4196, 1424},
            500ms, NetworkRate{8192.0, 2048.0}},
        {"No traffic", {1, L"Ethernet", 100, 400}, {1, L"Ethernet", 100, 400},
            1s, NetworkRate{0.0, 0.0}},
        {"Received counter decreased", {1, L"Ethernet", 100, 400}, {1, L"Ethernet", 99, 500},
            1s, std::nullopt},
        {"Sent counter decreased", {1, L"Ethernet", 100, 400}, {1, L"Ethernet", 200, 399},
            1s, std::nullopt},
        {"Zero network interval", {1, L"Ethernet", 100, 400}, {1, L"Ethernet", 200, 500},
            0s, std::nullopt},
        {"Negative network interval", {1, L"Ethernet", 100, 400}, {1, L"Ethernet", 200, 500},
            -1s, std::nullopt},
        {"Different interface", {1, L"Ethernet", 100, 400}, {2, L"Ethernet", 200, 500},
            1s, std::nullopt},
        {"Small delta in a large counter", {1, L"Ethernet", 1ull << 63, 0},
            {1, L"Ethernet", (1ull << 63) + 1, 1}, 2s, NetworkRate{0.5, 0.5}},
    };
}

int main() {
    int failed = 0;

    for (const auto& testCase : cpuUsageCases) {
        if (!testCpuUsage(testCase)) {
            failed++;
        }
    }

    if (!testGpuUsage()) {
        failed++;
    }

    for (const auto& testCase : memoryUsageCases) {
        if (!testMemoryUsage(testCase)) {
            failed++;
        }
    }

    for (const auto& testCase : networkRateCases) {
        if (!testNetworkRate(testCase)) {
            failed++;
        }
    }

    if (failed != 0) {
        std::cerr << failed << " test(s) failed\n";
        return 1;
    }

    std::cout << "All tests passed\n";
    return 0;
}
