// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include <QTimer>
#include <QWidget>

namespace book {
/**
 * @brief Small transparent, indeterminate activity indicator for the image view.
 *
 * GUI thread only. Animates while visible; never intercepts mouse input or
 * depends on scan progress. The controller decides when an operation ends.
 */
class ActivitySpinner final : public QWidget {
public:
    explicit ActivitySpinner(QWidget* parent);
protected:
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
private:
    static constexpr int segmentCount = 12;
    QTimer timer_;
    int phase_ = 0;
};
}
