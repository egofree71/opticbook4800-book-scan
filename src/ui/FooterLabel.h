// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include <QLabel>

namespace book {
/** @brief Single-line footer retaining full text for accessibility and hover.
 * Long filenames and notices elide rather than imposing a text-dependent
 * minimum width or an additional line of height.
 */
class FooterLabel final : public QLabel {
public:
    explicit FooterLabel(QWidget* parent);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
protected:
    void paintEvent(QPaintEvent*) override;
    bool event(QEvent* event) override;
private:
    QString visibleText() const;
};
}
