/**
 * @file lifod-miner.h
 * @author Nathan Emeott
 * @author Wyatt Cliff
 * @brief Public declarations for LiFOD compensation-symbol mining.
 */

#ifndef LIFOD_MINER_H
#define LIFOD_MINER_H

#include <string>

#include "lifod-types.h"

/**
 * @namespace lifod
 * Core types and algorithms for the LiFOD modulation scheme.
 */
namespace lifod {

/// @brief Configuration limits for compensation-symbol mining.
struct MinerParams {
    /// @brief Longest pattern considered, from two through six bits.
    uint8_t maxLen = 6;
    /// @brief Minimum fraction of the original input bits that a round must save.
    double minBonusRatio = 0.10;
    /// @brief Maximum number of codes in the CSC set (all patterns by default).
    size_t maxCscs = kHardMaxCscs;
};

/// @brief Mined compensation symbols and resource-use measurements.
struct MineResult {
    /// @brief Mined compensation symbol set.
    std::vector<Csc> set;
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
    CscMiner() = default;

    CscMiner(const CscMiner&) = default;
    CscMiner(CscMiner&&) = delete;
    CscMiner& operator=(const CscMiner&) = default;
    CscMiner& operator=(CscMiner&&) = delete;

    /// @brief Destroy a miner through its abstract interface.
    virtual ~CscMiner();
    /// @brief Mine a set of compensation symbols from a bit sequence.
    [[nodiscard]] virtual MineResult Mine(const Bits& bits, const MinerParams& params) const = 0;
    /// @brief Return the miner's stable method name.
    [[nodiscard]] virtual std::string Name() const = 0;
};

/// @brief Greedy baseline implementation of the compensation-symbol miner.
class GreedyMiner : public CscMiner {
   public:
    /// @brief Mine compensation symbols using the greedy baseline.
    [[nodiscard]] MineResult Mine(const Bits& bits, const MinerParams& params) const override;
    /// @brief Return the stable name "greedy".
    [[nodiscard]] std::string Name() const override;
};

} // namespace lifod

#endif
