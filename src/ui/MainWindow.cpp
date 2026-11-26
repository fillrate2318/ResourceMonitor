#include "MainWindow.h"
#include "ProcessTableModel.h"
#include "ui_MainWindow.h"

#include <algorithm>
#include <system_error>
#include <utility>

#include <QCheckBox>
#include <QGraphicsColorizeEffect>
#include <QLabel>
#include <QTimer>
#include <QStatusBar>
#include <QVBoxLayout>
#include <QWidget>
#include <QTableWidget>
#include <QAbstractItemView>
#include <QTabWidget>
#include <QTableView>

#include "../monitoring/MemoryUsage.h"
#include "../monitoring/windows/MemoryInfoReader.h"
#include "../monitoring/windows/CpuTopologyReader.h"
#include "../monitoring/windows/CpuFrequencyReader.h"
#include "../monitoring/windows/NetworkInterfaceReader.h"
#include "../monitoring/windows/ProcessListReader.h"
#include "../monitoring/NetworkRate.h"

namespace {
    constexpr double bytesPerGiB = 1073741824.0;

    QString formatNetworkRate(double bytesPerSecond) {
        const double kibibytesPerSecond = bytesPerSecond / 1024.0;
        if (kibibytesPerSecond > 0.0 && kibibytesPerSecond < 0.1) {
            return QStringLiteral("<0.1");
        }
        return QString::number(kibibytesPerSecond, 'f', 1);
    }
}

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    Ui::MainWindow ui;
    ui.setupUi(this);

    connect(
        ui.navigationList,
        &QListWidget::currentRowChanged,
        ui.stackedWidget,
        &QStackedWidget::setCurrentIndex
    );

    ui.navigationList->setCurrentRow(0);

    /*auto* centralWidget = new QWidget(this);
    auto* layout = new QVBoxLayout(centralWidget);

    cpuLabel_ = new QLabel(centralWidget);
    cpuLabel_->setText("Collecting data…");
    layout->addWidget(cpuLabel_);

    cpuTopologyLabel_ = new QLabel(centralWidget);
    layout->addWidget(cpuTopologyLabel_);

    cpuFrequencyLabel_ = new QLabel(centralWidget);
    layout->addWidget(cpuFrequencyLabel_);

    memoryLabel_ = new QLabel(centralWidget);
    layout->addWidget(memoryLabel_);

    logicalCpuTable_ = new QTableWidget(1, 2, centralWidget);
    logicalCpuTable_->setHorizontalHeaderLabels({"Logical processor", "Usage"});
    logicalCpuTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    logicalCpuTable_->setItem(0, 0, new QTableWidgetItem("Collecting data…"));
    layout->addWidget(logicalCpuTable_, 1);

    auto* tabs = new QTabWidget(this);
    tabs->addTab(centralWidget, "Overview");

    auto* processView = new QTableView(tabs);
    tabs->addTab(processView, "Processes");

    auto* networkTab = new QWidget(tabs);
    auto* networkLayout = new QVBoxLayout(networkTab);
    showAllNetworkInterfaces_ = new QCheckBox("Show all interfaces", networkTab);
    networkLayout->addWidget(showAllNetworkInterfaces_);

    networkTable_ = new QTableWidget(0, 3, networkTab);
    networkTable_->setHorizontalHeaderLabels(
        {"Interface", "Receive (KiB/s)", "Send (KiB/s)"});
    networkTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    networkLayout->addWidget(networkTable_, 1);
    tabs->addTab(networkTab, "Network");
    connect(showAllNetworkInterfaces_, &QCheckBox::toggled, this, &MainWindow::applyNetworkFilter);

    processModel_ = new ProcessTableModel(processView);
    processView->setModel(processModel_);

    setCentralWidget(tabs);

    try {
        cpuUsageReader_ = std::make_unique<LogicalCpuUsageReader>();
        logicalCpuInitError_.clear();
    } catch (const std::system_error& e) {
        setCpuNotAvailable();
        logicalCpuInitError_ = formatError("Logical CPU: %1 (PDH 0x%2)", e);
    }

    timer_ = new QTimer(this);
    connect(timer_, &QTimer::timeout, this, &MainWindow::updateDynamicMetrics);
    timer_->start(1000);

    updateStaticMetrics();
    updateDynamicMetrics();*/
}

void MainWindow::updateStaticMetrics() {
    try {
        const auto cpuTopology = readCpuTopology();
        topologyError_.clear();
        cpuTopologyLabel_->setText(QString("Physical core count: %1\nLogical processor count: %2")
            .arg(cpuTopology.physicalCoreCount).arg(cpuTopology.logicalProcessorCount));
    } catch (const std::runtime_error& e) {
        cpuTopologyLabel_->setText("CPU topology: N/A");
        topologyError_ = QString("CPU topology failed: %1")
            .arg(QString::fromLocal8Bit(e.what()));
    }
}

void MainWindow::updateDynamicMetrics() {
    QStringList errors;

    if (!topologyError_.isEmpty()) {
        errors.append(topologyError_);
    }

    if (!logicalCpuInitError_.isEmpty()) {
        errors.append(logicalCpuInitError_);
    }

    updateMemoryUsage(errors);
    updateLogicalCpuUsage(errors);
    updateCpuFrequency(errors);
    updateProcessList(errors);
    updateNetworkUsage(errors);

    if (errors.isEmpty()) {
        statusBar()->clearMessage();
    } else {
        statusBar()->showMessage(errors.join(" | "));
    }
}

void MainWindow::updateMemoryUsage(QStringList& errors) {
    try {
        const auto memoryInfo = readMemoryInfo();
        const auto memoryUsage = calculateMemoryUsage(memoryInfo);

        if (!memoryUsage) {
            memoryLabel_->setText("Memory usage: N/A");
            errors.append(QString("Memory sampling returned invalid data"));
            return;
        }

        memoryLabel_->setText(QString("RAM: %1 / %2 GiB (%3%)\nAvailable: %4 GiB")
            .arg(memoryUsage->usedBytes / bytesPerGiB, 0, 'f', 1)
            .arg(memoryInfo.totalBytes / bytesPerGiB, 0, 'f', 1)
            .arg(memoryUsage->usagePercent, 0, 'f', 1)
            .arg(memoryInfo.availableBytes / bytesPerGiB, 0, 'f', 1));
    } catch (const std::system_error& e) {
        memoryLabel_->setText("Memory usage: N/A");
        errors.append(QString("Memory sampling failed: %1").arg(
            QString::fromLocal8Bit(e.what())));
    }
}

void MainWindow::updateLogicalCpuUsage(QStringList& errors) {
    if (!cpuUsageReader_) {
        return;
    }

    try {
        const auto sample = cpuUsageReader_->sample();
        if (!sample) {
            return;
        }

        const auto total = sample->totalUsagePercent;
        if (!total) {
            cpuLabel_->setText("CPU usage: N/A");
        } else {
            cpuLabel_->setText(QString("CPU usage: %1%").arg(*total, 0, 'f', 1));
        }

        const auto& processors = sample->processors;
        const bool showGroup = std::ranges::any_of(processors, [](const LogicalCpuUsage& cpu) {
            return cpu.group != 0;
        });
        logicalCpuTable_->setRowCount(static_cast<int>(processors.size()));

        int row = 0;
        for (const auto& cpu : processors) {
            const auto name = showGroup
                ? QString("Group %1 / CPU %2").arg(cpu.group).arg(cpu.number)
                : QString("CPU %1").arg(cpu.number);
            const auto usage = cpu.usagePercent
                ? QString("%1%").arg(*cpu.usagePercent, 0, 'f', 1)
                : QString("N/A");

            logicalCpuTable_->setItem(row, 0, new QTableWidgetItem(name));
            logicalCpuTable_->setItem(row, 1, new QTableWidgetItem(usage));
            ++row;
        }
    } catch (const std::system_error& e) {
        setCpuNotAvailable();
        errors.append(formatError("Logical CPU: %1 (PDH 0x%2)", e));
    }
}

void MainWindow::updateCpuFrequency(QStringList& errors) {
    try {
        const auto freqs = readCpuFrequencies();
        if (freqs.empty()) {
            cpuFrequencyLabel_->setText(QString("CPU Frequency: N/A"));
            return;
        }
        const auto range = std::ranges::minmax(freqs);
        if (range.min != range.max) {
            cpuFrequencyLabel_->setText(QString("CPU Frequency: %1 GHz - %2 GHz")
                .arg(range.min / 1000.0, 0, 'f', 2)
                .arg(range.max / 1000.0, 0, 'f', 2));
        } else {
            cpuFrequencyLabel_->setText(QString("CPU Frequency: %1 GHz")
                .arg(range.min / 1000.0, 0, 'f', 2));
        }
    } catch (const std::system_error& e) {
        cpuFrequencyLabel_->setText("CPU Frequency: N/A");
        errors.append(formatError("CPU Frequency: %1 (NTSTATUS 0x%2)", e));
    }
}

void MainWindow::updateProcessList(QStringList& errors) {
    try {
        processModel_->setProcesses(readProcesses());
    } catch (const std::system_error& e) {
        errors.append(formatError("Processes: %1 (Win32 0x%2)", e));
    }
}

void MainWindow::updateNetworkUsage(QStringList& errors) {
    try {
        NetworkSnapshot currentSnapshot{std::chrono::steady_clock::now(), readNetworkInterfaces()};
        const auto& interfaces = currentSnapshot.interfaces;
        const auto* previous = previousNetworkSnapshot_ ? &*previousNetworkSnapshot_ : nullptr;
        const auto elapsed = previous
            ? currentSnapshot.sampledAt - previous->sampledAt
            : std::chrono::steady_clock::duration::zero();

        const auto rowCount = static_cast<int>(interfaces.size());
        networkTable_->setRowCount(rowCount);
        for (int row = 0; row < rowCount; ++row) {
            const auto& interface = interfaces[row];
            std::optional<NetworkRate> rate;
            if (previous) {
                const auto match = std::ranges::find(previous->interfaces,
                    interface.luid, &NetworkInterfaceCounters::luid);
                if (match != previous->interfaces.end()) {
                    rate = calculateNetworkRate(*match, interface, elapsed);
                }
            }

            const bool hasTraffic = rate && (rate->receivedBytesPerSecond > 0.0
                || rate->sentBytesPerSecond > 0.0);
            auto* name = new QTableWidgetItem(QString::fromStdWString(interface.name));
            name->setData(Qt::UserRole, hasTraffic);
            networkTable_->setItem(row, 0, name);
            networkTable_->setItem(row, 1, new QTableWidgetItem(
                rate ? formatNetworkRate(rate->receivedBytesPerSecond) : QStringLiteral("N/A")));
            networkTable_->setItem(row, 2, new QTableWidgetItem(
                rate ? formatNetworkRate(rate->sentBytesPerSecond) : QStringLiteral("N/A")));
        }

        applyNetworkFilter(showAllNetworkInterfaces_->isChecked());
        previousNetworkSnapshot_ = std::move(currentSnapshot);
    } catch (const std::system_error& e) {
        errors.append(formatError("Network: %1 (Win32 0x%2)", e));
    }
}

void MainWindow::applyNetworkFilter(bool showAll) {
    for (int row = 0; row < networkTable_->rowCount(); ++row) {
        const bool hasTraffic = networkTable_->item(row, 0)->data(Qt::UserRole).toBool();
        networkTable_->setRowHidden(row, !showAll && !hasTraffic);
    }
}

QString MainWindow::formatError(const char* format, const std::system_error& e) const {
    const auto code = QString::number(static_cast<quint32>(e.code().value()), 16).toUpper();
    const auto message = QString(format)
        .arg(QString::fromLocal8Bit(e.what()))
        .arg(code);
    return message;
}

void MainWindow::setCpuNotAvailable() {
    logicalCpuTable_->clearContents();
    logicalCpuTable_->setRowCount(1);
    logicalCpuTable_->setItem(0, 0, new QTableWidgetItem("Logical CPU usage: N/A"));
    cpuLabel_->setText("CPU usage: N/A");
}
