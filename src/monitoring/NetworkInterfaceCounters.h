#pragma once

#include <cstdint>
#include <string>

struct NetworkInterfaceCounters {
    std::uint64_t luid = 0;
    std::wstring name;
    std::uint64_t receivedBytes = 0;
    std::uint64_t sentBytes = 0;
    bool isPhysical = false;
    bool isWiFi = false;
    bool isUp = false;
};
