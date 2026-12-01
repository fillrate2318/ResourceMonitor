#include "GpuUsage.h"

#include <algorithm>
#include <cmath>
#include <cwctype>
#include <unordered_map>

namespace {
    constexpr std::wstring_view adapterPrefix = L"_luid_";

    std::optional<std::uint32_t> parseLuidPart(std::wstring_view text) {
        if (!text.starts_with(L"0x") && !text.starts_with(L"0X")) {
            return std::nullopt;
        }
        text.remove_prefix(2);
        if (text.empty() || text.size() > 8) {
            return std::nullopt;
        }

        constexpr std::wstring_view hexDigits = L"0123456789abcdef";
        std::uint32_t result = 0;
        for (const auto character : text) {
            const auto digit = hexDigits.find(static_cast<wchar_t>(std::towlower(character)));
            if (digit == std::wstring_view::npos) {
                return std::nullopt;
            }
            result = (result << 4) | static_cast<std::uint32_t>(digit);
        }
        return result;
    }

    std::optional<GpuAdapterId> parseAdapterId(std::wstring_view text) {
        const auto separator = text.find(L'_');
        if (separator == std::wstring_view::npos) {
            return std::nullopt;
        }

        const auto high = parseLuidPart(text.substr(0, separator));
        const auto low = parseLuidPart(text.substr(separator + 1));
        if (!high || !low) {
            return std::nullopt;
        }
        return GpuAdapterId{*high, *low};
    }
}

std::optional<GpuUsage> calculateGpuUsage(std::span<const GpuEngineUsage> engines) {
    std::unordered_map<std::wstring_view, double> usageByEngine;
    double busiestEngine = 0.0;
    std::wstring_view busiestAdapter;

    // PDH reports each process separately. The adapter LUID, physical GPU and
    // engine index together identify the engine whose time those processes share.
    for (const auto& engine : engines) {
        const auto name = engine.instanceName;
        const auto adapter = name.find(adapterPrefix);
        const auto physicalGpu = name.find(L"_phys_", adapter);
        const auto engineIndex = name.find(L"_eng_", physicalGpu);
        const auto engineType = name.find(L"_engtype_", engineIndex);
        if (!name.starts_with(L"pid_") || engineType == std::wstring_view::npos
                || !std::isfinite(engine.usagePercent) || engine.usagePercent < 0.0) {
            continue;
        }

        const auto key = name.substr(adapter, engineType - adapter);
        double& usage = usageByEngine[key];
        usage += engine.usagePercent;
        const auto adapterKey = name.substr(adapter, physicalGpu - adapter);
        if (busiestAdapter.empty() || usage > busiestEngine
                || (usage == busiestEngine && adapterKey < busiestAdapter)) {
            busiestEngine = usage;
            busiestAdapter = adapterKey;
        }
    }

    if (busiestAdapter.empty()) {
        return std::nullopt;
    }
    busiestAdapter.remove_prefix(adapterPrefix.size());
    return GpuUsage{std::min(busiestEngine, 100.0), parseAdapterId(busiestAdapter)};
}
