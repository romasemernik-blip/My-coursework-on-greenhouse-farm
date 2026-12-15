#pragma once

#include <algorithm>
#include <cstddef>
#include <QColor>
#include <QLinearGradient>
#include <QPainter>
#include <QPen>
#include <QPointF>
#include <QRectF>
#include <QString>

namespace greenhouse_map_painter {
inline void draw_floor(QPainter& painter, const QRectF& area) {
    QLinearGradient gradient(area.topLeft(), area.bottomRight());
    gradient.setColorAt(0.0, QColor("#f0f7ed"));
    gradient.setColorAt(1.0, QColor("#dcebdc"));
    painter.setPen(QPen(QColor("#78917d"), 2));
    painter.setBrush(gradient);
    painter.drawRoundedRect(area, 10, 10);
}

inline void draw_bed(QPainter& painter, const QRectF& rect,
                     std::size_t index, bool selected) {
    QLinearGradient soil_gradient(rect.topLeft(), rect.bottomLeft());
    soil_gradient.setColorAt(0.0, QColor("#b8895c"));
    soil_gradient.setColorAt(1.0, QColor("#805b3d"));
    painter.setBrush(soil_gradient);
    painter.setPen(QPen(selected ? QColor("#ffe66d") : QColor("#684a32"), selected ? 4 : 2));
    painter.drawRoundedRect(rect, 7, 7);
    painter.save();
    painter.setClipRect(rect.adjusted(5, 5, -5, -5));
    painter.setPen(QPen(QColor(255, 235, 205, 55), 1));
    const int stripe_count = std::max(0, static_cast<int>((rect.height() - 8.0) / 13.0) + 1);
    for (int stripe_index = 0; stripe_index < stripe_count; ++stripe_index) {
        const double stripe = rect.top() + 8.0 + static_cast<double>(stripe_index) * 13.0;
        painter.drawLine(QPointF(rect.left() + 4, stripe), QPointF(rect.right() - 4, stripe));
    }
    painter.restore();
    painter.setPen(Qt::white);
    painter.drawText(rect, Qt::AlignCenter, QString::number(static_cast<qulonglong>(index + 1)));
}
} // namespace greenhouse_map_painter
