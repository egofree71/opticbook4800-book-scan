// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

/**
 * @file
 * @brief Embedded theme, icon resources and common dialog controls.
 */
#include "Appearance.h"
#include <QApplication>
#include <QFile>
#include <QIcon>
#include <QResource>
#include <QHBoxLayout>
#include <QSlider>
#include <QSpinBox>
#include <stdexcept>

static void initializeStyleResources() {
    // scanner_ui is a static library; explicitly reference its resource object.
    Q_INIT_RESOURCE(styles);
}
static void registerToolbarResources() {
    // Explicit registration also pulls the resource object out of scanner_ui.
    Q_INIT_RESOURCE(toolbar);
}

namespace book {
namespace {
QIcon iconWithRasterFallback(const QString& path) {
    QIcon icon(path + QStringLiteral(".svg"));
    // Minimal Qt installations may lack the SVG icon engine.
    if (icon.pixmap(32, 32).isNull())
        icon = QIcon(path + QStringLiteral(".png"));
    return icon;
}
}
void applyDefaultAppearance(QApplication& app) {
    initializeStyleResources();
    app.setWindowIcon(iconWithRasterFallback(QStringLiteral(":/application/scanner")));
    QFile stylesheet(":/styles/modern-light.qss");
    if (!stylesheet.open(QIODevice::ReadOnly))
        throw std::runtime_error("Cannot load the embedded application stylesheet.");
    QApplication::setStyle("Fusion");
    app.setStyleSheet(QString::fromUtf8(stylesheet.readAll()));
}
void initializeToolbarResources() {
    registerToolbarResources();
}
QIcon embeddedToolbarIcon(const QString& name) {
    return iconWithRasterFallback(QStringLiteral(":/toolbar/") + name);
}
QSpinBox* createSpinBox(int min,int max,int value,QWidget* parent) {
    auto* box=new QSpinBox(parent);
    box->setRange(min,max);
    box->setValue(value);
    return box;
}
QWidget* createSliderRow(QSlider* slider,QWidget* value,QWidget* parent) {
    auto* row=new QWidget(parent);
    auto* layout=new QHBoxLayout(row);
    layout->setContentsMargins(0,0,0,0);
    layout->addWidget(slider,1);
    layout->addWidget(value);
    return row;
}
}
