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
#include "Class/Base/Header/Bed.h"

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

inline void draw_grid(QPainter& painter, const QRectF& area, double scale,
                      double length, double width) {
    painter.setPen(QPen(QColor("#d0dbd0"), 1, Qt::DotLine));
    const auto draw_vertical = [&painter, &area, scale](double x) {
        painter.drawLine(QPointF(area.left() + x * scale, area.top()),
                         QPointF(area.left() + x * scale, area.bottom()));
    };
    const auto draw_horizontal = [&painter, &area, scale](double y) {
        painter.drawLine(QPointF(area.left(), area.top() + y * scale),
                         QPointF(area.right(), area.top() + y * scale));
    };
    for (std::size_t step = 1; static_cast<double>(step) * 0.5 < length; ++step)
        draw_vertical(static_cast<double>(step) * 0.5);
    for (std::size_t step = 1; static_cast<double>(step) * 0.5 < width; ++step)
        draw_horizontal(static_cast<double>(step) * 0.5);
}

template <typename GreenhouseType, typename IsSelected>
inline void draw_beds(QPainter& painter, const GreenhouseType& greenhouse,
                      const QRectF& area, double scale, IsSelected is_selected) {
    for (std::size_t index = 0; index < greenhouse.get_bed_count(); ++index) {
        const Bed* bed = greenhouse.get_bed(index);
        if (bed == nullptr) continue;
        const QRectF bed_rect(area.left() + bed->get_position_x() * scale,
                              area.top() + bed->get_position_y() * scale,
                              bed->get_length() * scale, bed->get_width() * scale);
        draw_bed(painter, bed_rect, index, is_selected(index, bed));
    }
}

} // namespace greenhouse_map_painter
