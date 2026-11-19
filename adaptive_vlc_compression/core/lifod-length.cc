/**
 * @file lifod-length.cc
 * @author Wyatt Cliff
 * @brief Implementations for adaptive input-symbol width selection.
 */

#include "lifod-length.h"

#include <algorithm>

namespace lifod {

uint8_t DeviceMaxSymbolWidth(const DeviceBudget& dev) {
    // Check supported widths from largest to smallest; the two-bit width is the fallback.
    for (int width : {6, 4}) {
        const auto candidates = static_cast<double>(1U << width);
        if (candidates * dev.msPerCandidate <= dev.miningBudgetMs) {
            return static_cast<uint8_t>(width);
        }
    }
    return kMinPatternLen;
}

uint8_t AdaptiveSymbolWidth(double snrDb, const LengthThresholds& thr, const DeviceBudget& dev,
                            uint8_t configuredMaxWidth) {
    // The chosen width must satisfy channel quality, device budget, and user configuration.
    const uint8_t deviceCap = DeviceMaxSymbolWidth(dev);
    const uint8_t configuredCap = configuredMaxWidth >= 6 ? 6 : (configuredMaxWidth >= 4 ? 4 : 2);
    const uint8_t cap = std::min(deviceCap, configuredCap);
    const uint8_t channelWidth = snrDb >= thr.snrHighDb ? 6 : (snrDb >= thr.snrMidDb ? 4 : 2);
    return std::min(channelWidth, cap);
}

} // namespace lifod
