/** @file
 * @brief Independent 8-bit tonal correction and RGB saturation.
 */
#include "Tone.h"
#include <algorithm>
#include <cmath>

namespace book {
ToneCurve::ToneCurve(ToneSettings s, bool color)
    : color_(color), identity_(false), saturation_(color ? std::clamp(s.saturation,-100,100) : 0) {
    s.gamma=std::clamp(s.gamma,50,250);
    s.brightness=std::clamp(s.brightness,-100,100);
    s.contrast=std::clamp(s.contrast,-100,100);
    identity_=s.gamma==100 && s.brightness==0 && s.contrast==0 && saturation_==0;
    const double gain=std::exp2(s.contrast/50.0);
    // Compose in floating point, clamp and round once to preserve tonal levels.
    for(int i=0;i<256;++i) {
        const double gamma=std::pow(i/255.0,100.0/s.gamma);
        const double corrected=0.5+(gamma-0.5)*gain+s.brightness/200.0;
        lut_[i]=static_cast<unsigned char>(std::lround(255*std::clamp(corrected,0.0,1.0)));
    }
}
void ToneCurve::applyRow(unsigned char* row,int width) const noexcept {
    if(identity_) return;
    const int samples=width*(color_?3:1);
    for(int i=0;i<samples;++i) row[i]=lut_[row[i]];
    if(!saturation_) return;
    for(int x=0;x<width;++x) {
        auto* p=row+3*x;
        // Integer BT.601-like luma; coefficients sum to 256, preserving neutral grays.
        const int y=(77*p[0]+150*p[1]+29*p[2]+128)/256;
        for(int c=0;c<3;++c) {
            const int scaled=y*100+(int(p[c])-y)*(100+saturation_);
            p[c]=static_cast<unsigned char>((std::clamp(scaled,0,25500)+50)/100);
        }
    }
}
}
