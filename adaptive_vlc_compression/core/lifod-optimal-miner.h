/**
 * @file lifod-optimal-miner.h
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

/// @brief Optimal implementation of the compensation-symbol miner.
class OptimalMiner : public CscMiner {
   public:
    /// @brief Mine compensation symbols using the optimal approach.
    [[nodiscard]] static MineResult Mine(const Bits& bits, const MinerParams& params);
    /// @brief Return the stable name "optimal".
    [[nodiscard]] static std::string Name() { return "optimal"; }
};

} // namespace lifod
