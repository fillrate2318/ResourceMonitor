#pragma once

#include <chrono>
#include <deque>
#include <optional>

#include <QWidget>

class CpuUsageChart final : public QWidget {
public:
    explicit CpuUsageChart(QWidget* parent = nullptr);

    void appendSample(std::optional<double> usagePercent);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    using Clock = std::chrono::steady_clock;

    struct Sample {
        Clock::time_point timestamp;
        std::optional<double> usagePercent;
    };

    std::deque<Sample> samples_;
};
