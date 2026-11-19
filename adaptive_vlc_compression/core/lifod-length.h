/**
 * @file lifod-length.h
 * @author Wyatt Cliff
 * @brief Public declarations for adaptive input-symbol width selection.
 */

#ifndef LIFOD_LENGTH_H
#define LIFOD_LENGTH_H

#include "lifod-types.h"

/**
 * @namespace lifod
 * Core types and algorithms for the LiFOD modulation scheme.
 */
namespace lifod {

/// @brief Channel-quality thresholds for choosing an input-symbol width.
struct LengthThresholds {
    /// @brief SNR threshold for selecting six-bit symbols.
    double snrHighDb = 25.0;
    /// @brief SNR threshold for selecting four-bit symbols.
    double snrMidDb = 15.0;
};

/// @brief Device mining limits used to cap input-symbol width.
struct DeviceBudget {
    /// @brief Maximum mining time budget in milliseconds.
    double miningBudgetMs = 1e9;
    /// @brief Estimated milliseconds required per candidate.
    double msPerCandidate = 0.01;
};

/// @brief Return the largest supported width that fits the device mining budget.
uint8_t DeviceMaxSymbolWidth(const DeviceBudget& dev);

/// @brief Choose a supported width from channel quality and configured limits.
uint8_t AdaptiveSymbolWidth(double snrDb, const LengthThresholds& thr, const DeviceBudget& dev,
                            uint8_t configuredMaxWidth);

} // namespace lifod

#endif
