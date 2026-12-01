#pragma once

#include <chrono>
#include <memory>
#include <optional>
#include <system_error>
#include <vector>

#include <QMainWindow>
#include <ui_MainWindow.h>

#include "../monitoring/windows/GpuUsageReader.h"
#include "../monitoring/windows/LogicalCpuUsageReader.h"
#include "../monitoring/NetworkInterfaceCounters.h"

struct NetworkSnapshot {
    std::chrono::steady_clock::time_point sampledAt;
    std::vector<NetworkInterfaceCounters> interfaces;
};

class UsageChart;
class ProcessTableModel;
class QTimer;

class MainWindow : public QMainWindow {
public:
    explicit MainWindow(QWidget* parent = nullptr);

private:
    void updateStaticMetrics();
    void updateDynamicMetrics();

    void updateMemoryUsage(QStringList& errors);
    void updateLogicalCpuUsage(QStringList& errors);
    void updateCpuFrequency(QStringList& errors);
    void updateGpuUsage(QStringList& errors);
    void updateProcessList(QStringList& errors);
    void updateNetworkUsage(QStringList& errors);
    void applyNetworkFilter(bool showAll);

    QString formatError(const char* format, const std::system_error& e) const;
    void setCpuNotAvailable();

    Ui::MainWindow ui_;

    std::unique_ptr<LogicalCpuUsageReader> cpuUsageReader_;
    UsageChart* cpuUsageChart_ = nullptr;

    std::unique_ptr<GpuUsageReader> gpuUsageReader_;
    UsageChart* gpuUsageChart_ = nullptr;

    std::optional<NetworkSnapshot> previousNetworkSnapshot_;

    ProcessTableModel* processModel_ = nullptr;


    QTimer* timer_ = nullptr;

    QString topologyError_;
    QString logicalCpuInitError_;
    QString gpuInitError_;
};
