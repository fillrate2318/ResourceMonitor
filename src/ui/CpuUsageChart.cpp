#include "CpuUsageChart.h"

#include <cmath>

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>

namespace {
    constexpr auto historyDuration = std::chrono::seconds(60);
}

CpuUsageChart::CpuUsageChart(QWidget* parent) : QWidget(parent) {
    const auto description = tr("CPU usage over the last %1 seconds (0–100%)").arg(historyDuration.count());
    setObjectName(QStringLiteral("cpuUsageChart"));
    setAccessibleName(description);
    setToolTip(description);
}

void CpuUsageChart::appendSample(std::optional<double> usagePercent) {
    if (usagePercent && (!std::isfinite(*usagePercent) || *usagePercent < 0.0 || *usagePercent > 100.0)) {
        usagePercent.reset();
    }

    const auto now = Clock::now();
    samples_.push_back({now, usagePercent});

    while (samples_.front().timestamp < now - historyDuration) {
        samples_.pop_front();
    }

    update();
}

void CpuUsageChart::paintEvent(QPaintEvent*) {
    const auto plot = QRectF(rect()).adjusted(1.0, 1.0, -1.0, -1.0);
    if (samples_.empty() || plot.isEmpty()) {
        return;
    }

    const QColor accent(70, 186, 255);
    QLinearGradient fill(plot.topLeft(), plot.bottomLeft());
    auto topColor = accent;
    topColor.setAlpha(100);
    auto bottomColor = accent;
    bottomColor.setAlpha(28);
    fill.setColorAt(0.0, topColor);
    fill.setColorAt(1.0, bottomColor);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(accent, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));

    QPolygonF segment;
    const auto drawSegment = [&] {
        if (segment.size() == 1) {
            painter.drawPoint(segment.front());
        } else if (!segment.isEmpty()) {
            QPainterPath area;
            area.addPolygon(segment);
            area.lineTo(segment.back().x(), plot.bottom());
            area.lineTo(segment.front().x(), plot.bottom());
            area.closeSubpath();
            painter.fillPath(area, fill);
            painter.drawPolyline(segment);
        }
        segment.clear();
    };

    const auto latest = samples_.back().timestamp;
    for (const auto& sample : samples_) {
        if (!sample.usagePercent) {
            drawSegment();
            continue;
        }

        const auto age = std::chrono::duration<double>(latest - sample.timestamp).count();
        const auto x = plot.right() - plot.width() * age / historyDuration.count();
        const auto y = plot.bottom() - plot.height() * *sample.usagePercent / 100.0;
        segment.append(QPointF(x, y));
    }
    drawSegment();
}
