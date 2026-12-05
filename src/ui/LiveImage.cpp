// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

/** @file
 * @brief Display-only preview correction and incremental, bounded-resolution sampling.
 */
#include "LiveImage.h"
#include "Tone.h"
#include <algorithm>

namespace book {
QImage adjustedPreview(const QImage& source, ToneSettings settings, bool color) {
    QImage adjusted=source.copy();
    const ToneCurve curve(settings,color);
    for(int y=0;y<adjusted.height();++y) curve.applyRow(adjusted.scanLine(y),adjusted.width());
    return adjusted;
}
void LiveImage::append(const Frame& frame, int rows, const ToneCurve* colorCurve) {
    if (!initialized_) {
        initialized_=true;
        // Preserve the aspect ratio; display memory is bounded even at 1200 dpi.
        constexpr int maxDimension=1200;
        const int longest=std::max({frame.width,frame.height,maxDimension});
        image_=QImage(std::max(1,frame.width*maxDimension/longest),
                      std::max(1,frame.height*maxDimension/longest),QImage::Format_RGB32);
        if (!image_.isNull()) image_.fill(qRgb(220,220,220));
    }
    if (image_.isNull()) return; // A display allocation failure must not invalidate the scan.
    while (nextRow_ < image_.height()) {
        const int y=nextRow_*frame.height/image_.height();
        if (y >= rows) break;
        const auto* source=frame.pixels.data()+static_cast<size_t>(y)*frame.stride;
        auto* target=reinterpret_cast<QRgb*>(image_.scanLine(nextRow_));
        for (int x=0; x<image_.width(); ++x) {
            const int sx=x*frame.width/image_.width();
            if (frame.mode==Mode::Color) {
                unsigned char rgb[]{source[3*sx],source[3*sx+1],source[3*sx+2]};
                if (colorCurve) colorCurve->applyRow(rgb,1);
                target[x]=qRgb(rgb[0],rgb[1],rgb[2]);
            } else {
                int gray;
                if (frame.mode == Mode::Gray) {
                    gray = source[sx];
                } else {
                    // SANE mono pixels are packed MSB first, with 1 meaning black.
                    const bool black = source[sx / 8] & (0x80 >> (sx % 8));
                    gray = black ? 0 : 255;
                }
                target[x]=qRgb(gray,gray,gray);
            }
        }
        ++nextRow_;
    }
}
}
