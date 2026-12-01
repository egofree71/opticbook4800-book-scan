#pragma once
#include <array>

namespace book {
/// Independent user adjustments; gamma is stored in hundredths, other values in percent.
struct ToneSettings {
    int gamma = 100; ///< 50–250 inclusive; 100 is identity.
    int brightness = 0; ///< -100–100; full range offset is ±0.5.
    int contrast = 0; ///< -100–100; gain is 2^(contrast/50).
    int saturation = 0; ///< -100–100; ignored for grayscale.
};

/** @brief Composes tonal adjustments once, then transforms RGB8 or Gray8 rows in place.
 *  No allocations or image ownership. Neutral settings preserve every byte.
 */
class ToneCurve {
public:
    /// Clamp settings to supported ranges; color enables RGB saturation.
    explicit ToneCurve(ToneSettings settings, bool color);
    /// Apply to exactly width pixels; row padding is never accessed or changed.
    void applyRow(unsigned char* row, int width) const noexcept;
private:
    std::array<unsigned char,256> lut_{};
    bool color_;
    bool identity_;
    int saturation_;
};
}
