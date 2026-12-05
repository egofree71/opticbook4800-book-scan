// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

/** @file
 * @brief Bounded, GUI-only animation for an active scanning or file operation.
 */
#include "ActivitySpinner.h"
#include <QPainter>
#include <QShowEvent>
#include <QHideEvent>

namespace book {
ActivitySpinner::ActivitySpinner(QWidget* parent): QWidget(parent), timer_(this) {
    setFixedSize(64, 64);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    // One full revolution per second. Only this small widget needs repainting.
    timer_.setInterval(1000 / segmentCount);
    connect(&timer_, &QTimer::timeout, this, [this] {
        phase_ = (phase_ + 1) % segmentCount;
        update();
    });
}

void ActivitySpinner::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    phase_ = 0;
    timer_.start();
    update();
}

void ActivitySpinner::hideEvent(QHideEvent* event) {
    timer_.stop();
    QWidget::hideEvent(event);
}

void ActivitySpinner::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(width() / 2.0, height() / 2.0);
    // A translucent backing keeps the light segments legible on both dark
    // and white pages without hiding the underlying image.
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 0, 0, 85));
    painter.drawEllipse(QPointF(0, 0), 30, 30);
    for (int segment = 0; segment < segmentCount; ++segment) {
        const int age = (phase_ - segment + segmentCount) % segmentCount;
        const int opacity = 235 - age * 17;
        painter.setPen(QPen(QColor(255, 255, 255, opacity), 4.5,
                            Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(QPointF(0, -13), QPointF(0, -24));
        painter.rotate(360.0 / segmentCount);
    }
}
}
