/**
 * @file lifod-miner.h
 * @author Nathan Emeott
 * @author Wyatt Cliff
 * @brief Public declarations for LiFOD compensation-symbol mining.
 */

#pragma once

#include <algorithm>
#include <chrono>
#include <string>

#include "lifod-types.h"
#include "lifod-length.h"

/**
 * @namespace lifod
 * Core types and algorithms for the LiFOD modulation scheme.
 */
namespace lifod {

inline double elapsed_seconds(std::chrono::steady_clock::time_point start_time) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start_time).count();
}

inline unsigned get_bit_pattern_value(const Bits& bit_stream, size_t bit_idx, uint8_t bit_pattern_length) {
    unsigned bit_pattern_value = 0;
    for (uint8_t pattern_bit_idx = 0; pattern_bit_idx < bit_pattern_length; ++pattern_bit_idx) {
        bit_pattern_value = (bit_pattern_value << 1) | bit_stream[bit_idx + pattern_bit_idx];
    }
    return bit_pattern_value;
}

inline uint8_t clamp_pattern_length(uint8_t bit_pattern_length) {
    return std::min<uint8_t>(std::max<uint8_t>(bit_pattern_length, kMinPatternLen), kMaxPatternLen);
}

/// @brief Configuration limits for compensation-symbol mining.
struct MinerParams {
    /// @brief Longest pattern considered, from two through six bits.
    uint8_t maxLen = 6;
    /// @brief Minimum fraction of the original input bits that a round must save.
    double minBonusRatio = 0.10;
    /// @brief Maximum number of codes in the CSC set (all patterns by default).
    size_t maxCscs = kHardMaxCscs;
    /// @brief Use channel quality and device limits to select the maximum pattern length.
    bool adaptiveLength = false;
    /// @brief Channel SNR used when adaptiveLength is enabled.
    double snrDb = 0;
    /// @brief Channel-quality thresholds used when adaptiveLength is enabled.
    LengthThresholds thresholds;
    /// @brief Device limits used when adaptiveLength is enabled.
    DeviceBudget device;
};

/// @brief Mined compensation symbols and resource-use measurements.
struct MineResult {
    /// @brief Mined compensation symbol set.
    std::vector<Csc> set;
    /// @brief Maximum pattern length used by the miner.
    uint8_t maxLenUsed = 0;
    /// @brief Measured wall-clock mining duration in seconds.
    double miningSeconds = 0;
    /// @brief Estimated memory used by the miner's own data structures.
    size_t workingSetBytes = 0;
    /// @brief Number of mining rounds performed.
    int rounds = 0;
};

/// @brief Abstract interface for a compensation-symbol mining strategy.
class CscMiner {
   public:
    CscMiner() = delete;
    virtual ~CscMiner() = delete;
    CscMiner(const CscMiner&) = delete;
    CscMiner(CscMiner&&) = delete;
    CscMiner& operator=(const CscMiner&) = delete;
    CscMiner& operator=(CscMiner&&) = delete;

    /// @brief Mine a set of compensation symbols from a bit sequence.
    [[nodiscard]] static MineResult Mine(const Bits& bits, const MinerParams& params);
    /// @brief Return the miner's stable method name.
    [[nodiscard]] static std::string Name();
};

} // namespace lifod
