#pragma once

#include <memory>
#include <system_error>

#include <QMainWindow>
#include <ui_MainWindow.h>

#include "../monitoring/windows/LogicalCpuUsageReader.h"
#include "../monitoring/NetworkInterfaceCounters.h"

struct NetworkSnapshot {
    std::chrono::steady_clock::time_point sampledAt;
    std::vector<NetworkInterfaceCounters> interfaces;
};

class QLabel;
class QCheckBox;
class QTableWidget;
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
    void updateProcessList(QStringList& errors);
    void updateNetworkUsage(QStringList& errors);
    void applyNetworkFilter(bool showAll);

    QString formatError(const char* format, const std::system_error& e) const;
    void setCpuNotAvailable();

    std::unique_ptr<LogicalCpuUsageReader> cpuUsageReader_;

    std::optional<NetworkSnapshot> previousNetworkSnapshot_;

    QLabel* cpuLabel_ = nullptr;
    QLabel* cpuTopologyLabel_ = nullptr;
    QLabel* cpuFrequencyLabel_ = nullptr;
    QLabel* memoryLabel_ = nullptr;

    ProcessTableModel* processModel_ = nullptr;

    QTableWidget* logicalCpuTable_ = nullptr;
    QTableWidget* networkTable_ = nullptr;
    QCheckBox* showAllNetworkInterfaces_ = nullptr;

    QTimer* timer_ = nullptr;

    QString topologyError_;
    QString logicalCpuInitError_;
};
