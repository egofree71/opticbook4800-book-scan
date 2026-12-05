// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

class QDialog;
class QIcon;

namespace book {
/** Populate an already parented About dialog, including close-button behavior.
 * The caller owns the modal interlock and connects finished before opening it.
 */
void populateAboutDialog(QDialog* dialog, const QIcon& applicationIcon);
}
