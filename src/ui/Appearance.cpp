// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

/**
 * @file
 * @brief Applies the embedded Qt Widgets theme and icon at application startup.
 */
#include "Appearance.h"
#include <QApplication>
#include <QFile>
#include <QIcon>
#include <QResource>
#include <stdexcept>

static void initializeStyleResources() {
    // scanner_ui is a static library; explicitly reference its resource object.
    Q_INIT_RESOURCE(styles);
}

namespace book {
void applyDefaultAppearance(QApplication& app) {
    initializeStyleResources();
    QIcon icon(QStringLiteral(":/application/scanner.svg"));
    if (icon.pixmap(32, 32).isNull())
        icon = QIcon(QStringLiteral(":/application/scanner.png"));
    app.setWindowIcon(icon);
    QFile stylesheet(":/styles/modern-light.qss");
    if (!stylesheet.open(QIODevice::ReadOnly))
        throw std::runtime_error("Cannot load the embedded application stylesheet.");
    QApplication::setStyle("Fusion");
    app.setStyleSheet(QString::fromUtf8(stylesheet.readAll()));
}
}
