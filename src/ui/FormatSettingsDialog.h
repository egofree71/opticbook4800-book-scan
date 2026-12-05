// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

class QCheckBox;
class QDialog;
class QIcon;
class QString;
class QSpinBox;

namespace book {
/** Content of a caller-owned modal encoder dialog. Widget edits are local;
 * the caller decides when to execute the dialog and commit accepted values.
 */
class FormatSettingsDialog {
public:
    struct Values {
        int quality; ///< JPEG quality, 1 to 100.
        int tiffCompression; ///< 1 for LZW, 0 for uncompressed.
    };
    /// Populate the tracked dialog for jpg or tif; it owns all child widgets and must outlive this view.
    FormatSettingsDialog(QDialog& dialog, const QString& format, Values initial, const QIcon& cancelIcon);
    /// Read staged values; the unedited encoder's value is unchanged.
    Values values() const;
private:
    Values initial_;
    QSpinBox* quality_=nullptr;
    QCheckBox* compression_=nullptr;
};
}
