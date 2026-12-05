// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include <array>

namespace book {
/// Independent user adjustments; gamma is stored in hundredths, other values in percent.
struct ToneSettings {
    static constexpr int minGamma = 1, maxGamma = 400;
    int gamma = 100; ///< 1–400 inclusive; 100 is identity.
    int brightness = 0; ///< -100–100; offset in percent of the full 8-bit range.
    int contrast = 0; ///< -100–100; -100 flattens, +100 thresholds at the midpoint.
    int saturation = 0; ///< -100–100; ignored for grayscale.
};

/// Application defaults, distinct from the neutral transformation.
constexpr ToneSettings defaultToneSettings(bool color) noexcept {
    return color ? ToneSettings{120,15,35,0} : ToneSettings{200,0,0,0};
}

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
