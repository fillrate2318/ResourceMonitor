#include "MainWindow.h"
#include "ProcessTableModel.h"
#include "UsageChart.h"

#include <algorithm>
#include <utility>

#include <QSortFilterProxyModel>
#include <QTimer>
#include <QVBoxLayout>

#include "../monitoring/MemoryUsage.h"
#include "../monitoring/NetworkRate.h"
#include "../monitoring/windows/CpuFrequencyReader.h"
#include "../monitoring/windows/CpuTopologyReader.h"
#include "../monitoring/windows/MemoryInfoReader.h"
#include "../monitoring/windows/NetworkInterfaceReader.h"
#include "../monitoring/windows/ProcessListReader.h"

namespace {
    constexpr double bytesPerGiB = 1073741824.0;
    constexpr int refreshIntervalMs = 1000;

    UsageChart* addUsageChart(QWidget* frame, QColor accent, const QString& description, const QString& name) {
        auto* layout = new QVBoxLayout(frame);
        layout->setContentsMargins(2, 2, 2, 2);
        auto* chart = new UsageChart(accent, description, frame);
        chart->setObjectName(name);
        layout->addWidget(chart);
        return chart;
    }

    QString formatNetworkRate(double bytesPerSecond) {
        const double kibibytesPerSecond = bytesPerSecond / 1024.0;
        if (kibibytesPerSecond > 0.0 && kibibytesPerSecond < 0.1) {
            return QStringLiteral("<0.1");
        }
        return QString::number(kibibytesPerSecond, 'f', 1);
    }

    QString formatMegabits(double bytesPerSecond) {
        const double megabitsPerSecond = bytesPerSecond * 8.0 / 1'000'000.0;
        if (megabitsPerSecond > 0.0 && megabitsPerSecond < 0.01) {
            return QStringLiteral("<0.01");
        }
        return QString::number(megabitsPerSecond, 'f', 2);
    }
}

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    ui_.setupUi(this);

    connect(
        ui_.navigationList,
        &QListWidget::currentRowChanged,
        ui_.stackedWidget,
        &QStackedWidget::setCurrentIndex
    );
    ui_.navigationList->setCurrentRow(0);

    cpuUsageChart_ = addUsageChart(ui_.cpuChart, QColor(70, 186, 255),
        tr("CPU usage over the last %1 seconds (0–100%)"), QStringLiteral("cpuUsageChart"));
    gpuUsageChart_ = addUsageChart(ui_.gpuChart, QColor(86, 223, 134),
        tr("GPU usage over the last %1 seconds (0–100%)"), QStringLiteral("gpuUsageChart"));

    auto* processFilter = new QSortFilterProxyModel(ui_.processTable);
    processModel_ = new ProcessTableModel(processFilter);
    processFilter->setSourceModel(processModel_);
    processFilter->setFilterCaseSensitivity(Qt::CaseInsensitive);
    processFilter->setFilterKeyColumn(-1);
    ui_.processTable->setModel(processFilter);
    ui_.processSearch->setEnabled(true);
    connect(ui_.processSearch, &QLineEdit::textChanged,
        processFilter, &QSortFilterProxyModel::setFilterFixedString);

    ui_.showAllNetworkInterfaces->setEnabled(true);
    connect(ui_.showAllNetworkInterfaces, &QCheckBox::toggled, this, &MainWindow::applyNetworkFilter);

    try {
        cpuUsageReader_ = std::make_unique<LogicalCpuUsageReader>();
    } catch (const std::system_error& e) {
        setCpuNotAvailable();
        logicalCpuInitError_ = formatError("Logical CPU: %1 (PDH 0x%2)", e);
    }

    try {
        gpuUsageReader_ = std::make_unique<GpuUsageReader>();
    } catch (const std::system_error& e) {
        gpuInitError_ = formatError("GPU usage: %1 (PDH 0x%2)", e);
    }

    updateStaticMetrics();
    updateDynamicMetrics();

    timer_ = new QTimer(this);
    connect(timer_, &QTimer::timeout, this, &MainWindow::updateDynamicMetrics);
    timer_->start(refreshIntervalMs);
    ui_.overviewStatus->setText(tr("Update every %1 s").arg(refreshIntervalMs / 1000));
}

void MainWindow::updateStaticMetrics() {
    try {
        const auto cpuTopology = readCpuTopology();
        topologyError_.clear();
        ui_.cpuTopology->setText(tr("%1 cores / %2 threads")
            .arg(cpuTopology.physicalCoreCount).arg(cpuTopology.logicalProcessorCount));
    } catch (const std::runtime_error& e) {
        ui_.cpuTopology->setText(tr("Topology unavailable"));
        topologyError_ = tr("CPU topology failed: %1").arg(QString::fromLocal8Bit(e.what()));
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
    updateGpuUsage(errors);
    updateProcessList(errors);
    updateNetworkUsage(errors);

    statusBar()->showMessage(errors.join(QStringLiteral(" | ")));
}

void MainWindow::updateMemoryUsage(QStringList& errors) {
    try {
        const auto memoryInfo = readMemoryInfo();
        if (const auto usage = calculateMemoryUsage(memoryInfo)) {
            const double totalGiB = memoryInfo.totalBytes / bytesPerGiB;
            ui_.memoryValue->setText(tr("%1%").arg(usage->usagePercent, 0, 'f', 1));
            ui_.memoryDetail->setText(tr("%1 / %2 GiB")
                .arg(usage->usedBytes / bytesPerGiB, 0, 'f', 1).arg(totalGiB, 0, 'f', 1));
            ui_.installedRamValue->setText(tr("%1 GiB").arg(totalGiB, 0, 'f', 1));
            ui_.availableRamValue->setText(tr("%1 GiB").arg(memoryInfo.availableBytes / bytesPerGiB, 0, 'f', 1));
            return;
        }
        errors.append(tr("Memory sampling returned invalid data"));
    } catch (const std::system_error& e) {
        errors.append(tr("Memory sampling failed: %1").arg(QString::fromLocal8Bit(e.what())));
    }

    for (auto* label : {ui_.memoryValue, ui_.memoryDetail, ui_.installedRamValue, ui_.availableRamValue}) {
        label->setText(tr("N/A"));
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
        cpuUsageChart_->appendSample(total);
        ui_.cpuValue->setText(total ? tr("%1%").arg(*total, 0, 'f', 1) : tr("N/A"));
    } catch (const std::system_error& e) {
        setCpuNotAvailable();
        errors.append(formatError("Logical CPU: %1 (PDH 0x%2)", e));
    }
}

void MainWindow::updateCpuFrequency(QStringList& errors) {
    try {
        const auto freqs = readCpuFrequencies();
        if (freqs.empty()) {
            ui_.cpuFrequency->setText(tr("Frequency unavailable"));
            return;
        }

        const auto range = std::ranges::minmax(freqs);
        if (range.min == range.max) {
            ui_.cpuFrequency->setText(tr("%1 GHz").arg(range.min / 1000.0, 0, 'f', 2));
        } else {
            ui_.cpuFrequency->setText(tr("%1–%2 GHz")
                .arg(range.min / 1000.0, 0, 'f', 2).arg(range.max / 1000.0, 0, 'f', 2));
        }
    } catch (const std::system_error& e) {
        ui_.cpuFrequency->setText(tr("Frequency unavailable"));
        errors.append(formatError("CPU Frequency: %1 (NTSTATUS 0x%2)", e));
    }
}

void MainWindow::updateGpuUsage(QStringList& errors) {
    std::optional<GpuUsageSample> sample;
    if (gpuUsageReader_) {
        try {
            sample = gpuUsageReader_->sample();
        } catch (const std::system_error& e) {
            errors.append(formatError("GPU usage: %1 (PDH 0x%2)", e));
        }
    } else {
        errors.append(gpuInitError_);
    }

    const auto usage = sample ? std::optional{sample->usagePercent} : std::nullopt;
    ui_.gpuValue->setText(usage ? tr("%1%").arg(*usage, 0, 'f', 1) : tr("N/A"));
    gpuUsageChart_->appendSample(usage);

    if (sample) {
        const auto model = QString::fromStdWString(sample->adapterName);
        ui_.gpuUsageDetail->setText(model.isEmpty() ? tr("Model unavailable") : model);
        ui_.gpuUsageDetail->setToolTip(model);
    }
}

void MainWindow::updateProcessList(QStringList& errors) {
    try {
        auto processes = readProcesses();
        qulonglong threadCount = 0;
        for (const auto& process : processes) {
            threadCount += process.threadCount;
        }
        ui_.threadCountValue->setText(QString::number(threadCount));
        processModel_->setProcesses(std::move(processes));
    } catch (const std::system_error& e) {
        ui_.threadCountValue->setText(tr("N/A"));
        errors.append(formatError("Processes: %1 (Win32 0x%2)", e));
    }
}

void MainWindow::updateNetworkUsage(QStringList& errors) {
    std::optional<NetworkRate> wifiRate;
    std::optional<NetworkRate> physicalRate;
    bool hasActiveWiFi = false;
    bool interfacesRead = false;
    const auto addRate = [](std::optional<NetworkRate>& total, const NetworkRate& rate) {
        if (!total) {
            total = rate;
            return;
        }
        total->receivedBytesPerSecond += rate.receivedBytesPerSecond;
        total->sentBytesPerSecond += rate.sentBytesPerSecond;
    };
    try {
        NetworkSnapshot currentSnapshot{std::chrono::steady_clock::now(), readNetworkInterfaces()};
        interfacesRead = true;
        const auto& interfaces = currentSnapshot.interfaces;
        const auto* previous = previousNetworkSnapshot_ ? &*previousNetworkSnapshot_ : nullptr;
        const auto elapsed = previous
            ? currentSnapshot.sampledAt - previous->sampledAt
            : std::chrono::steady_clock::duration::zero();

        const auto rowCount = static_cast<int>(interfaces.size());
        ui_.networkTable->setRowCount(rowCount);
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

            const bool activePhysical = interface.isPhysical && interface.isUp;
            const bool activeWiFi = activePhysical && interface.isWiFi;
            hasActiveWiFi = hasActiveWiFi || activeWiFi;
            if (rate && activePhysical) {
                addRate(physicalRate, *rate);
                if (activeWiFi) {
                    addRate(wifiRate, *rate);
                }
            }

            const bool hasTraffic = rate && (rate->receivedBytesPerSecond > 0.0
                || rate->sentBytesPerSecond > 0.0);
            auto* name = new QTableWidgetItem(QString::fromStdWString(interface.name));
            name->setData(Qt::UserRole, hasTraffic);
            ui_.networkTable->setItem(row, 0, name);
            ui_.networkTable->setItem(row, 1, new QTableWidgetItem(
                rate ? formatNetworkRate(rate->receivedBytesPerSecond) : tr("N/A")));
            ui_.networkTable->setItem(row, 2, new QTableWidgetItem(
                rate ? formatNetworkRate(rate->sentBytesPerSecond) : tr("N/A")));
        }

        applyNetworkFilter(ui_.showAllNetworkInterfaces->isChecked());
        previousNetworkSnapshot_ = std::move(currentSnapshot);
    } catch (const std::system_error& e) {
        errors.append(formatError("Network: %1 (Win32 0x%2)", e));
    }

    const auto setSummary = [this](QLabel* receive, QLabel* send, const std::optional<NetworkRate>& rate) {
        receive->setText(rate ? formatMegabits(rate->receivedBytesPerSecond) : tr("N/A"));
        send->setText(rate ? tr("Send %1 Mbps").arg(formatMegabits(rate->sentBytesPerSecond)) : tr("Send unavailable"));
    };
    setSummary(ui_.networkValue, ui_.networkSecondary, wifiRate);
    setSummary(ui_.trafficValue, ui_.trafficSecondary, physicalRate);
    ui_.networkDetail->setText(interfacesRead && !hasActiveWiFi ? tr("Disconnected") : tr("Receive (Mbps)"));
    ui_.trafficDetail->setText(tr("Receive (Mbps)"));
    ui_.trafficMeta->setText(tr("Physical adapters"));
}

void MainWindow::applyNetworkFilter(bool showAll) {
    for (int row = 0; row < ui_.networkTable->rowCount(); ++row) {
        const bool hasTraffic = ui_.networkTable->item(row, 0)->data(Qt::UserRole).toBool();
        ui_.networkTable->setRowHidden(row, !showAll && !hasTraffic);
    }
}

QString MainWindow::formatError(const char* format, const std::system_error& e) const {
    const auto code = QString::number(static_cast<quint32>(e.code().value()), 16).toUpper();
    return QString::fromUtf8(format).arg(QString::fromLocal8Bit(e.what()), code);
}

void MainWindow::setCpuNotAvailable() {
    cpuUsageChart_->appendSample(std::nullopt);
    ui_.cpuValue->setText(tr("N/A"));
}
