// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include "Scanner.h"
#include <QImage>

namespace book {
class ToneCurve;
/**
 * @brief Build a bounded display-only image from completed acquisition rows.
 * Worker-thread only; samples pixels without copying the full frame. Unreceived
 * rows are neutral gray. Published QImage copies are immutable snapshots.
 */
class LiveImage {
public:
    /// Consume completed rows [0, rows); frame geometry is fixed for this acquisition.
    /// Optional RGB curve corrects sampled Color pixels without changing the source or placeholder.
    void append(const Frame& frame, int rows, const ToneCurve* colorCurve=nullptr);
    const QImage& image() const { return image_; }
private:
    QImage image_;
    int nextRow_=0; ///< Next destination row to sample.
    bool initialized_=false;
};
}
