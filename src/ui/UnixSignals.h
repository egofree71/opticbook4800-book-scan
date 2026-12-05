// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

class QWidget;

namespace book {
/**
 * @brief Convert ordinary Unix termination signals into GUI close requests.
 * Construct once before QApplication or other threads; keep alive until all
 * threads have stopped. Linux signalfd avoids executing Qt in a signal handler.
 * The termination signals stay blocked for the lifetime of the process.
 */
class UnixSignals {
public:
    UnixSignals();
    ~UnixSignals();
    UnixSignals(const UnixSignals&) = delete;
    UnixSignals& operator=(const UnixSignals&) = delete;
    /// Dispatch SIGINT, SIGTERM and SIGHUP to the existing deferred close path.
    void watch(QWidget& window);
private:
    int fd_ = -1;
};
}
