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

    /** @brief these estimated mining times are based off earlier tests for each 
                CSC length (on optimal_adaptive_length.txt/csv)
    */
    const double kMsPerMbit[kMaxPatternLen + 1] = {0.0, 0.0, 2.39, 5.97, 15.08, 14.92, 25.48};
    
/// @brief Channel-quality thresholds for choosing an input-symbol width.
struct LengthThresholds {
    /// @brief SNR threshold for selecting six-bit symbols.
    double snrHighDb = 12.0;
    /// @brief SNR threshold for selecting four-bit symbols.
    double snrMidDb = 8.0;

    /// @brief  Trying this for 3 and 5 bit lengths
    bool oddWidths = true;
};

/// @brief Device mining limits used to cap input-symbol width.
struct DeviceBudget {
    /// @brief Maximum mining time budget in milliseconds.
    double miningBudgetMs = 1e9;
    /// @brief Estimated milliseconds required per candidate.
    double msPerCandidate = 0.01;

    /// The mining cost factor for device specific optimizations 
    double speedFactor = 1.0;
};


/**
 * @brief Estimate the mining time required for a given symbol width. 
 * Using this instead of a strict SNR approach
 * @param width The symbol width to estimate mining time for.
 * @param dev The device budget constraints.
 * @return The estimated mining time in milliseconds.
 */
double EstimateMiningMs(uint8_t width, size_t windowBits, const DeviceBudget& dev);

/// @brief Return the largest supported width that fits the device mining budget.
uint8_t DeviceMaxSymbolWidth(const DeviceBudget& dev, size_t windowBits = 0);

/// @brief Choose a supported width from channel quality and configured limits.
uint8_t AdaptiveSymbolWidth(double snrDb, const LengthThresholds& thr, const DeviceBudget& dev,
                            uint8_t configuredMaxWidth, size_t windowBits = 0);

} // namespace lifod

#endif
