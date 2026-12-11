/**
 * @file lifod-length.cc
 * @author Wyatt Cliff
 * @brief Implementations for adaptive input-symbol width selection.
 */

#include "lifod-length.h"

#include <algorithm>

namespace lifod {

/**
 * @brief Clamp a width to the supported range.
 * @param width The width to clamp.
 * @return The clamped width.
 * Helper function
 */
uint8_t ClampWidth(uint8_t width) 
{
    return std::clamp(width, kMinPatternLen, kMaxPatternLen);
}

/**
 *  @brief Choose a supported width from channel quality and configured limits.
 *  @param snrDb The channel SNR in decibels.
 *  @param thr The channel-quality thresholds for width selection.
 *  @return The selected width, clamped to the supported range.
 */
uint8_t ChannelWidth(double snrDb, const LengthThresholds& thr) 
{
    if (!thr.oddWidths) {
        return snrDb >= thr.snrHighDb ? 6 : (snrDb >= thr.snrMidDb ? 4 : 2);
    }
    const double half = (thr.snrHighDb - thr.snrMidDb) / 2.0;
    if (snrDb >= thr.snrHighDb) {
        return 6;
    }
    if (snrDb >= thr.snrHighDb - half) {
        return 5;
    }
    if (snrDb >= thr.snrMidDb) {
        return 4;
    }
    if (snrDb >= thr.snrMidDb - half) {
        return 3;
    }
    return 2;
}

/**
 * Using this for our new CSC measurements!! Not strictly SNR based 
 */
double EstimateMiningMs(uint8_t width, size_t windowBits, const DeviceBudget& dev) 
{
return kMsPerMbit[ClampWidth(width)] * (static_cast<double>(windowBits) / 1e6) * dev.speedFactor;
}

uint8_t DeviceMaxSymbolWidth(const DeviceBudget& dev, size_t windowBits) {
    // Check supported widths from largest to smallest; the two-bit width is the fallback.
    for (uint8_t width = kMaxPatternLen; width > kMinPatternLen; --width) {
        if (EstimateMiningMs(width, windowBits, dev) <= dev.miningBudgetMs) {
            return width;
        }
    }
    return kMinPatternLen;
}

uint8_t AdaptiveSymbolWidth(double snrDb, const LengthThresholds& thr, const DeviceBudget& dev,
                            uint8_t configuredMaxWidth, size_t windowBits) {
    // The chosen width must satisfy channel quality, device budget, and user configuration.
    const uint8_t deviceCap = DeviceMaxSymbolWidth(dev, windowBits);
    const uint8_t configuredCap = ClampWidth(configuredMaxWidth);
    const uint8_t cap = std::min(deviceCap, configuredCap);
    return std::min(ChannelWidth(snrDb, thr), cap);
}

} // namespace lifod
