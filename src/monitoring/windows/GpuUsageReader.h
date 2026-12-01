#pragma once

#include <memory>
#include <optional>
#include <string>

struct GpuUsageSample {
    double usagePercent;
    std::wstring adapterName;
};

class GpuUsageReader {
public:
    GpuUsageReader();
    GpuUsageReader(const GpuUsageReader&) = delete;
    ~GpuUsageReader();

    GpuUsageReader& operator=(const GpuUsageReader&) = delete;
    std::optional<GpuUsageSample> sample();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
