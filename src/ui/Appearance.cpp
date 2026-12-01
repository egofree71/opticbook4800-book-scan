/**
 * @file
 * @brief Applies the embedded Qt Widgets theme at application startup.
 */
#include "Appearance.h"
#include <QApplication>
#include <QFile>
#include <QResource>
#include <stdexcept>

static void initializeStyleResources() {
    // scanner_ui is a static library; explicitly reference its resource object.
    Q_INIT_RESOURCE(styles);
}

namespace book {
void applyDefaultAppearance(QApplication& app) {
    initializeStyleResources();
    QFile stylesheet(":/styles/modern-light.qss");
    if (!stylesheet.open(QIODevice::ReadOnly))
        throw std::runtime_error("Cannot load the embedded application stylesheet.");
    QApplication::setStyle("Fusion");
    app.setStyleSheet(QString::fromUtf8(stylesheet.readAll()));
}
}
