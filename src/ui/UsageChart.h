#pragma once

#include <chrono>
#include <deque>
#include <optional>

#include <QColor>
#include <QWidget>

class UsageChart final : public QWidget {
public:
    UsageChart(QColor accent, const QString& description, QWidget* parent = nullptr);

    void appendSample(std::optional<double> usagePercent);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    using Clock = std::chrono::steady_clock;

    struct Sample {
        Clock::time_point timestamp;
        std::optional<double> usagePercent;
    };

    QColor accent_;
    std::deque<Sample> samples_;
};
