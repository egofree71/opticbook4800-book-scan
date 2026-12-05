// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

/** @file
 * @brief Independent 8-bit tonal correction and hue-preserving RGB saturation.
 */
#include "Tone.h"
#include <algorithm>
#include <cmath>

namespace book {
ToneCurve::ToneCurve(ToneSettings s, bool color)
    : color_(color), identity_(false), saturation_(color ? std::clamp(s.saturation,-100,100) : 0) {
    s.gamma=std::clamp(s.gamma,ToneSettings::minGamma,ToneSettings::maxGamma);
    s.brightness=std::clamp(s.brightness,-100,100);
    s.contrast=std::clamp(s.contrast,-100,100);
    identity_=s.gamma==100 && s.brightness==0 && s.contrast==0 && saturation_==0;
    // Match the reference adjustment scales and order, retaining fractional
    // contrast values until the final rounding to preserve tonal levels.
    // The reference adds 0.5 before truncation toward zero, deliberately
    // producing asymmetric offsets for negative and positive brightness.
    const int offset=static_cast<int>(s.brightness*255/100.0+0.5);
    const double gain=s.contrast==100 ? 0.0 : s.contrast>0
        ? 1.0/(1.0-s.contrast/100.0) : 1.0+s.contrast/100.0;
    for(int i=0;i<256;++i) {
        const int t=std::clamp(i+offset,0,255);
        const double u=s.contrast==100 ? (t>128 ? 255.0 : 0.0)
            : std::clamp(128+(t-128)*gain,0.0,255.0);
        // Non-neutral gamma uses a one-level black floor for tonal equivalence.
        const double y=s.gamma==100 ? u : 255*std::pow(std::max(u,1.0)/255.0,100.0/s.gamma);
        lut_[i]=static_cast<unsigned char>(std::lround(y));
    }
}
void ToneCurve::applyRow(unsigned char* row,int width) const noexcept {
    if(identity_) return;
    const int samples=width*(color_?3:1);
    for(int i=0;i<samples;++i) row[i]=lut_[row[i]];
    if(!saturation_) return;
    const double requestedGain=1.0+saturation_/100.0;
    for(int x=0;x<width;++x) {
        auto* p=row+3*x;
        const int lo=std::min({p[0],p[1],p[2]});
        const int hi=std::max({p[0],p[1],p[2]});
        if(lo==hi) continue;
        const double midpoint=(hi+lo)/2.0;
        const double halfRange=(hi-lo)/2.0;
        // Limit the common gain rather than clipping channels separately;
        // hue and HSL lightness are preserved up to final quantization.
        const double gain=std::min(requestedGain,std::min(midpoint,255-midpoint)/halfRange);
        for(int c=0;c<3;++c)
            p[c]=static_cast<unsigned char>(std::lround(std::clamp(midpoint+(p[c]-midpoint)*gain,0.0,255.0)));
    }
}
}
