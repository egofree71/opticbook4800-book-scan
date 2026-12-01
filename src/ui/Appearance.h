#pragma once

class QApplication;

namespace book {
/** @brief Applies the embedded light theme before creating any windows. */
void applyDefaultAppearance(QApplication& app);
}
