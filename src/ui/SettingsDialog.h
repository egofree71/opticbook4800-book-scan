// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include "Tone.h"
#include <QImage>
#include <QRectF>
#include <array>

class QDialog;
class QIcon;
class QRadioButton;
class QSpinBox;

namespace book {
/** Caller-owned Settings dialog content. Stages image adjustments and threshold
 * choices without acquiring images, persisting settings or changing the session.
 */
class SettingsDialog {
public:
    struct Values {
        std::array<ToneSettings,2> tones; ///< Color and Gray respectively.
        int threshold; ///< Manual binary threshold, 0 to 255.
        bool adaptiveThreshold;
    };
    struct Preview {
        QImage image; ///< Immutable real Color platen, null when unavailable.
        QRectF bounds, crop; ///< Physical platen and selection in millimeters.
    };
    /// Build the content in an already tracked dialog; it owns all widgets and must outlive this view.
    SettingsDialog(QDialog& dialog, Values initial, const Preview& preview,
                   bool adaptiveSupported, const QIcon& cancelIcon);
    /// Read staged values; keep the adaptive preference if its control is disabled.
    Values values() const;
private:
    class TonePage;
    TonePage* colorPage_;
    TonePage* grayPage_;
    QSpinBox* threshold_;
    QRadioButton* automatic_;
    bool adaptiveSupported_, initialAdaptive_;
};
}
