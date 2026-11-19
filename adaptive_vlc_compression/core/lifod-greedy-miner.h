/**
 * @file lifod-greedy-miner.h
 * @author Nathan Emeott
 * @author Wyatt Cliff
 * @brief Public declarations for LiFOD compensation-symbol mining.
 */

#pragma once

#include <string>

#include "lifod-miner.h"

/**
 * @namespace lifod
 * Core types and algorithms for the LiFOD modulation scheme.
 */
namespace lifod {

/// @brief Greedy baseline implementation of the compensation-symbol miner.
class GreedyMiner : public CscMiner {
   public:
    /// @brief Mine compensation symbols using the greedy baseline.
    [[nodiscard]] static MineResult Mine(const Bits& bits, const MinerParams& params);
    /// @brief Return the stable name "greedy".
    [[nodiscard]] static std::string Name() { return "greedy"; }
};

} // namespace lifod
