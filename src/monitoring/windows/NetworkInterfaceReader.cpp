#include "NetworkInterfaceReader.h"

#include <memory>
#include <system_error>

#include <ws2tcpip.h>
#include <iphlpapi.h>

std::vector<NetworkInterfaceCounters> readNetworkInterfaces() {
    MIB_IF_TABLE2* rawTable = nullptr;
    const auto status = GetIfTable2(&rawTable);
    if (status != NO_ERROR) {
        throw std::system_error(static_cast<int>(status), std::system_category(),
            "GetIfTable2 failed");
    }

    const std::unique_ptr<MIB_IF_TABLE2, decltype(&FreeMibTable)> table{rawTable, &FreeMibTable};
    std::vector<NetworkInterfaceCounters> interfaces;
    interfaces.reserve(table->NumEntries);

    for (ULONG index = 0; index < table->NumEntries; ++index) {
        const auto& row = table->Table[index];
        interfaces.push_back({row.InterfaceLuid.Value, row.Alias, row.InOctets, row.OutOctets});
    }

    return interfaces;
}
