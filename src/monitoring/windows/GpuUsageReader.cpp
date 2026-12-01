#include "GpuUsageReader.h"

#include "../GpuUsage.h"

#include <system_error>
#include <vector>

#include <windows.h>
#include <dxgi1_4.h>
#include <pdh.h>
#include <pdhmsg.h>

namespace {
    struct ReleaseCom {
        void operator()(IUnknown* object) const {
            object->Release();
        }
    };

    bool isMissingData(PDH_STATUS status) {
        return status == static_cast<PDH_STATUS>(PDH_NO_DATA)
            || status == static_cast<PDH_STATUS>(PDH_CSTATUS_NO_INSTANCE)
            || status == static_cast<PDH_STATUS>(PDH_INVALID_DATA);
    }
}

struct GpuUsageReader::Impl {
    PDH_HQUERY query = nullptr;
    PDH_HCOUNTER counter = nullptr;
    bool hasPreviousSample = false;
    std::unique_ptr<IDXGIFactory4, ReleaseCom> adapterFactory;

    std::wstring readAdapterName(GpuAdapterId adapterId) {
        if (!adapterFactory || !adapterFactory->IsCurrent()) {
            IDXGIFactory4* factory = nullptr;
            if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) {
                adapterFactory.reset();
                return {};
            }
            adapterFactory.reset(factory);
        }

        const LUID luid{adapterId.lowPart, static_cast<LONG>(adapterId.highPart)};
        IDXGIAdapter1* adapter = nullptr;
        if (FAILED(adapterFactory->EnumAdapterByLuid(luid, IID_PPV_ARGS(&adapter)))) {
            return {};
        }

        const std::unique_ptr<IDXGIAdapter1, ReleaseCom> adapterRef(adapter);
        DXGI_ADAPTER_DESC1 description{};
        if (FAILED(adapterRef->GetDesc1(&description))) {
            return {};
        }
        return description.Description;
    }

    ~Impl() {
        if (query) {
            PdhCloseQuery(query);
        }
    }
};

GpuUsageReader::GpuUsageReader() : impl_(std::make_unique<Impl>()) {
    auto status = PdhOpenQueryW(nullptr, 0, &impl_->query);
    if (status != ERROR_SUCCESS) {
        throw std::system_error(status, std::system_category(), "Failed to open PDH query");
    }

    status = PdhAddEnglishCounterW(
        impl_->query, LR"(\GPU Engine(*)\Utilization Percentage)", 0, &impl_->counter
    );
    if (status != ERROR_SUCCESS) {
        throw std::system_error(status, std::system_category(), "Failed to add GPU engine counter");
    }
}

GpuUsageReader::~GpuUsageReader() = default;

std::optional<GpuUsageSample> GpuUsageReader::sample() {
    auto status = PdhCollectQueryData(impl_->query);
    if (status != ERROR_SUCCESS) {
        impl_->hasPreviousSample = false;
        if (isMissingData(status)) {
            return std::nullopt;
        }
        throw std::system_error(status, std::system_category(), "Failed to collect GPU engine sample");
    }

    if (!impl_->hasPreviousSample) {
        impl_->hasPreviousSample = true;
        return std::nullopt;
    }

    DWORD bufferSize = 0;
    DWORD itemCount = 0;
    status = PdhGetFormattedCounterArrayW(impl_->counter, PDH_FMT_DOUBLE, &bufferSize, &itemCount, nullptr);
    if (isMissingData(status) || (status == ERROR_SUCCESS && itemCount == 0)) {
        return std::nullopt;
    }
    if (status != static_cast<PDH_STATUS>(PDH_MORE_DATA)) {
        throw std::system_error(status, std::system_category(), "Failed to determine GPU counter array size");
    }

    auto buffer = std::make_unique<BYTE[]>(bufferSize);
    auto* items = reinterpret_cast<PPDH_FMT_COUNTERVALUE_ITEM_W>(buffer.get());
    status = PdhGetFormattedCounterArrayW(impl_->counter, PDH_FMT_DOUBLE, &bufferSize, &itemCount, items);
    if (isMissingData(status) || status == static_cast<PDH_STATUS>(PDH_MORE_DATA)) {
        return std::nullopt;
    }
    if (status != ERROR_SUCCESS) {
        throw std::system_error(status, std::system_category(), "Failed to read GPU counter array");
    }

    std::vector<GpuEngineUsage> engines;
    engines.reserve(itemCount);
    for (DWORD i = 0; i < itemCount; ++i) {
        const auto& item = items[i];
        if (item.szName && (item.FmtValue.CStatus == PDH_CSTATUS_VALID_DATA
                || item.FmtValue.CStatus == PDH_CSTATUS_NEW_DATA)) {
            engines.push_back({item.szName, item.FmtValue.doubleValue});
        }
    }
    const auto usage = calculateGpuUsage(engines);
    if (!usage) {
        return std::nullopt;
    }

    return GpuUsageSample{
        usage->usagePercent,
        usage->adapterId ? impl_->readAdapterName(*usage->adapterId) : std::wstring{}
    };
}
