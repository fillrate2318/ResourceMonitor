# ResourceMonitor

ResourceMonitor is a desktop system resource monitor for Windows built with C++20 and Qt 6. It refreshes metrics every second.

## Features

- **Overview** shows current CPU and GPU usage, 60-second usage charts for both, CPU frequency, physical core and logical processor counts, RAM usage, and Wi-Fi traffic. GPU usage is the utilization of the busiest engine across all adapters with available Windows performance counters. The GPU card shows the model of the adapter reporting that usage.
- **Processes** lists running processes by name, PID, and thread count. The search box filters all three columns without regard to case.
- **Network** shows combined receive and send rates for active physical adapters, along with rates for individual interfaces. By default, the table shows interfaces with traffic. Select **Show all interfaces** to see every interface.

The disk card and the memory and network charts are currently placeholders.

## Screenshots

### Overview

![Overview of CPU and GPU load, memory usage, and Wi-Fi traffic](docs/screenshots/overview.png)

### Processes

![Process list with PIDs, thread counts, and a search box](docs/screenshots/processes.png)

### Network

![Network traffic summary and interface table](docs/screenshots/network.png)

## Build and run

Building requires Windows, CMake 4.2 or later, a compiler with C++20 support, and Qt 6 with the Core and Widgets modules. This example uses MSVC 2022 for x64 and Ninja.

Open **Developer PowerShell for VS 2022** with the x64 environment and run the following commands from the project root. Set `$qtDir` to the path to your Qt installation for MSVC x64.

```powershell
$qtDir = 'C:\Qt\6.12.0\msvc2022_64'
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$qtDir"
cmake --build build
$env:PATH = "$qtDir\bin;$env:PATH"
.\build\ResourceMonitor.exe
```

## Tests

After building, use CTest to run the tests for metric calculations and the process table model.

```powershell
ctest --test-dir build --output-on-failure
```

## License

[MIT](LICENSE)
