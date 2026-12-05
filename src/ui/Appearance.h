// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

class QApplication;

namespace book {
/** @brief Applies the embedded light theme and application icon before creating any windows. */
void applyDefaultAppearance(QApplication& app);
}
