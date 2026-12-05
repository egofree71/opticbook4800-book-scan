// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

/** @file
 * @brief Single-line, eliding footer with unclipped descenders.
 */
#include "FooterLabel.h"
#include <QPainter>
#include <QHelpEvent>
#include <QStyle>
#include <QToolTip>
#include <algorithm>

namespace book {
FooterLabel::FooterLabel(QWidget* parent) : QLabel(parent) {
    setTextFormat(Qt::PlainText);
    setWordWrap(false);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}
QSize FooterLabel::sizeHint() const {
    // Rasterized descenders (notably underscores) can extend below
    // the nominal font height. Leave two logical pixels on each side.
    return QSize(QLabel::sizeHint().width(), fontMetrics().height() + 4 +
                 contentsMargins().top() + contentsMargins().bottom());
}
QSize FooterLabel::minimumSizeHint() const {
    return QSize(0, sizeHint().height());
}
void FooterLabel::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setFont(font());
    style()->drawItemText(&painter, contentsRect(), int(alignment()) | Qt::TextSingleLine | Qt::TextDontClip,
                          palette(), isEnabled(), visibleText(), foregroundRole());
}
bool FooterLabel::event(QEvent* event) {
    if (event->type() == QEvent::ToolTip) {
        if (visibleText() != text())
            QToolTip::showText(static_cast<QHelpEvent*>(event)->globalPos(), text(), this);
        else
            QToolTip::hideText();
        return true;
    }
    return QLabel::event(event);
}
QString FooterLabel::visibleText() const {
    return fontMetrics().elidedText(text(), Qt::ElideRight, std::max(0, contentsRect().width()));
}
}
