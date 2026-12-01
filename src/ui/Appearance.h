#pragma once

class QApplication;

namespace book {
/** @brief Applies the embedded light theme and application icon before creating any windows. */
void applyDefaultAppearance(QApplication& app);
}
