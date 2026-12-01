#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

struct GpuEngineUsage {
    std::wstring_view instanceName;
    double usagePercent;
};

struct GpuAdapterId {
    std::uint32_t highPart;
    std::uint32_t lowPart;

    bool operator==(const GpuAdapterId&) const = default;
};

struct GpuUsage {
    double usagePercent;
    std::optional<GpuAdapterId> adapterId;

    bool operator==(const GpuUsage&) const = default;
};

std::optional<GpuUsage> calculateGpuUsage(std::span<const GpuEngineUsage> engines);
