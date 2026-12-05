// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

/** @file
 * @brief Linux termination-signal bridge to the Qt event loop.
 */
#include "UnixSignals.h"
#include <QSocketNotifier>
#include <QWidget>
#include <cerrno>
#include <csignal>
#include <pthread.h>
#include <sys/signalfd.h>
#include <system_error>
#include <unistd.h>

namespace book {
UnixSignals::UnixSignals() {
    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGINT);
    sigaddset(&mask, SIGTERM);
    sigaddset(&mask, SIGHUP);
    // New Qt and backend threads inherit the mask, so none can receive a
    // default termination action while the scanner is moving.
    const int error = pthread_sigmask(SIG_BLOCK, &mask, nullptr);
    if (error) throw std::system_error(error, std::generic_category(), "Block termination signals");
    fd_ = signalfd(-1, &mask, SFD_NONBLOCK | SFD_CLOEXEC);
    if (fd_ < 0) throw std::system_error(errno, std::generic_category(), "Create termination signal descriptor");
}
UnixSignals::~UnixSignals() { close(fd_); }
void UnixSignals::watch(QWidget& window) {
    auto* notifier = new QSocketNotifier(fd_, QSocketNotifier::Read, &window);
    QObject::connect(notifier, &QSocketNotifier::activated, &window, [this, &window] {
        // Drain a burst together; repeated signals use the same idempotent
        // deferred close path and cannot bypass SANE cleanup or save policy.
        signalfd_siginfo signal{};
        bool requested = false;
        ssize_t count;
        do {
            count = read(fd_, &signal, sizeof(signal));
            if (count == sizeof(signal)) requested = true;
        } while (count == sizeof(signal) || (count < 0 && errno == EINTR));
        if (requested) window.close();
    });
}
}
