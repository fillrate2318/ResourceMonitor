#pragma once

#include <chrono>
#include <optional>

#include "NetworkInterfaceCounters.h"

struct NetworkRate {
    double receivedBytesPerSecond = 0.0;
    double sentBytesPerSecond = 0.0;
};

std::optional<NetworkRate> calculateNetworkRate(
    const NetworkInterfaceCounters& previous,
    const NetworkInterfaceCounters& current,
    std::chrono::steady_clock::duration elapsed);
