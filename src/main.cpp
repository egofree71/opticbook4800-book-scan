// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

/**
 * @file
 * @brief Application startup, permission policy and per-user instance lock.
 */
#include "ui/MainWindow.h"
#include "ui/Appearance.h"
#include "ui/UnixSignals.h"
#include <iostream>
#include <string_view>
#include <QApplication>
#include <QDir>
#include <QLockFile>
#include <QMessageBox>
#include <QStandardPaths>
int main(int argc,char** argv) try {
    if(argc==2 && std::string_view(argv[1])=="--version") {
        std::cout<<"OpticBook 4800 Book Scan "<<OPTICBOOK_BOOK_SCAN_VERSION<<'\n';
        return 0;
    }
    book::UnixSignals termination;
    // umask is process-wide; capture it before Qt can start any threads.
    book::initializePagePermissions();
    QApplication app(argc,argv);
    book::applyDefaultAppearance(app);
    QCoreApplication::setOrganizationName("OpticBook4800");
    QCoreApplication::setApplicationName("OpticBook4800BookScan");
    QCoreApplication::setApplicationVersion(QStringLiteral(OPTICBOOK_BOOK_SCAN_VERSION));
    app.setApplicationDisplayName(QStringLiteral("OpticBook 4800 Book Scan"));
    app.setDesktopFileName(QStringLiteral("opticbook4800-book-scan"));
    // No SANE handle exists during either startup error. Use the same signal
    // bridge to dismiss the modal dialog rather than leaving signals pending.
    const auto startupError = [&termination](QMessageBox::Icon icon, const QString& text) {
        QMessageBox dialog(icon, QObject::tr("OpticBook 4800 Book Scan"), text, QMessageBox::Ok);
        termination.watch(dialog);
        dialog.exec();
    };
    const auto config = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    if (config.isEmpty() || !QDir().mkpath(config)) {
        startupError(QMessageBox::Critical, QObject::tr("Cannot create the application configuration directory."));
        return 1;
    }
    QLockFile lock(QDir(config).filePath("instance.lock"));
    // Do not declare a long-running scanning session stale based on lock age.
    lock.setStaleLockTime(0);
    if (!lock.tryLock(0)) {
        startupError(QMessageBox::Warning, QObject::tr("Another instance is running or the application lock is unavailable."));
        return 1;
    }
    // Exit only after the controller has closed SANE on its owner thread.
    app.setQuitOnLastWindowClosed(false);
    book::MainWindow window;
    termination.watch(window);
    QObject::connect(&window, &book::MainWindow::exitRequested, &app,
                     [&app](int code){ app.exit(code); });
    return app.exec();
}
catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
