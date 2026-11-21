#include "NetworkRate.h"

std::optional<NetworkRate> calculateNetworkRate(
    const NetworkInterfaceCounters& previous,
    const NetworkInterfaceCounters& current,
    std::chrono::steady_clock::duration elapsed) {
    if (previous.luid != current.luid
        || elapsed <= std::chrono::steady_clock::duration::zero()
        || current.receivedBytes < previous.receivedBytes
        || current.sentBytes < previous.sentBytes) {
        return std::nullopt;
    }

    const auto receivedBytes = current.receivedBytes - previous.receivedBytes;
    const auto sentBytes = current.sentBytes - previous.sentBytes;
    const double seconds = std::chrono::duration<double>(elapsed).count();

    return NetworkRate{receivedBytes / seconds, sentBytes / seconds};
}
