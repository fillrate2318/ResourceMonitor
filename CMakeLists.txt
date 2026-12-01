cmake_minimum_required(VERSION 4.2)
project(ResourceMonitor)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Core)

qt_standard_project_setup()

add_executable(ResourceMonitor src/main.cpp
        src/monitoring/CpuTimes.h
        src/monitoring/CpuUsage.h
        src/monitoring/CpuUsage.cpp
        src/monitoring/windows/CpuTimesReader.h
        src/monitoring/windows/CpuTimesReader.cpp
        src/ui/MainWindow.cpp
        src/ui/MainWindow.h
        src/ui/MainWindow.ui
        src/ui/UsageChart.cpp
        src/ui/UsageChart.h
        src/monitoring/GpuUsage.cpp
        src/monitoring/GpuUsage.h
        src/monitoring/windows/GpuUsageReader.cpp
        src/monitoring/windows/GpuUsageReader.h
        resources/resources.qrc
        src/monitoring/MemoryInfo.h
        src/monitoring/windows/MemoryInfoReader.h
        src/monitoring/windows/MemoryInfoReader.cpp
        src/monitoring/MemoryUsage.h
        src/monitoring/MemoryUsage.cpp
        src/monitoring/CpuTopology.h
        src/monitoring/windows/CpuTopologyReader.h
        src/monitoring/windows/CpuTopologyReader.cpp
        src/monitoring/windows/LogicalCpuUsageReader.cpp
        src/monitoring/windows/LogicalCpuUsageReader.h
        src/monitoring/windows/CpuFrequencyReader.h
        src/monitoring/windows/CpuFrequencyReader.cpp
        src/monitoring/windows/ProcessListReader.h
        src/monitoring/windows/ProcessListReader.cpp
        src/monitoring/NetworkInterfaceCounters.h
        src/monitoring/NetworkRate.h
        src/monitoring/NetworkRate.cpp
        src/monitoring/windows/NetworkInterfaceReader.h
        src/monitoring/windows/NetworkInterfaceReader.cpp
        src/ui/ProcessTableModel.cpp
        src/ui/ProcessTableModel.h
)

set_target_properties(ResourceMonitor PROPERTIES AUTORCC ON)

target_link_libraries(ResourceMonitor PRIVATE
        Qt6::Widgets Qt6::Core
        pdh
        dxgi
        PowrProf
        Iphlpapi
)

enable_testing()

add_executable(MonitoringTests tests/MonitoringTests.cpp
        src/monitoring/CpuUsage.cpp
        src/monitoring/GpuUsage.cpp
        src/monitoring/MemoryUsage.cpp
        src/monitoring/NetworkRate.cpp
        src/monitoring/ProcessInfo.h
)

target_include_directories(MonitoringTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

add_test(NAME MonitoringTests COMMAND MonitoringTests)

add_executable(ProcessTableModelTests
        tests/ProcessTableModelTests.cpp
        src/ui/ProcessTableModel.cpp
)

target_include_directories(ProcessTableModelTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(ProcessTableModelTests PRIVATE Qt6::Core)

add_test(NAME ProcessTableModelTests COMMAND ProcessTableModelTests)
set_tests_properties(ProcessTableModelTests PROPERTIES
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
)
