// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

class QApplication;
class QIcon;
class QSlider;
class QSpinBox;
class QString;
class QWidget;

namespace book {
/** @brief Applies the embedded light theme and application icon before creating any windows. */
void applyDefaultAppearance(QApplication& app);
/// Explicitly register the toolbar resource collection before creating its widgets.
void initializeToolbarResources();
/// Use the embedded vector icon, with the matching raster fallback.
QIcon embeddedToolbarIcon(const QString& name);
/// Create a parent-owned spin box with an inclusive range and initial value.
QSpinBox* createSpinBox(int min,int max,int value,QWidget* parent);
/// Create the common zero-margin slider and numeric-value row.
QWidget* createSliderRow(QSlider* slider,QWidget* value,QWidget* parent);
}
