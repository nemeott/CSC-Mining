/**
 * @file lifod-experiment.h
 * @author Wyatt Cliff
 * @brief Public declarations for LiFOD experiment configuration and results.
 */

#ifndef LIFOD_EXPERIMENT_H
#define LIFOD_EXPERIMENT_H

#include <functional>
#include <optional>
#include <string>

#include "lifod-length.h"
#include "lifod-miner.h"
#include "lifod-types.h"

/**
 * @namespace lifod
 * Core types and algorithms for the LiFOD modulation scheme.
 */
namespace lifod {

/// @brief Compression method selected for an experiment.
enum class Method : uint8_t {
    /// @brief Plain OOK without compression.
    kOok,
    /// @brief LiFOD greedy-mining baseline.
    kGreedy,
    /// @brief LiFOD but not greedy.
    kOptimal,
    /// @brief Adaptive input-symbol width with Huffman coding.
    kProposed,
    /// @brief VPPM modulation.
    kVppm
};

/// @brief Parse a stable method name into its method value.
bool ParseMethod(const std::string& method_string, Method& method);

/// @brief Configuration for one simulated experiment.
struct ExperimentConfig {
    /// @brief Compression method used for the experiment.
    Method method = Method::kProposed;
    /// @brief Limits and thresholds for compensation-symbol mining.
    MinerParams miner;
    /// @brief Maximum input-symbol width for the proposed method.
    uint8_t maxSymbolWidth = 6;
    /// @brief SNR measured by the ns-3 VLC channel model.
    std::optional<double> channelSnrDb;
    /// @brief BER measured by the ns-3 VLC channel model.
    std::optional<double> channelBer;
    /// @brief Target dimming level.
    double dimming = 0.5;
    /// @brief Multiplier applied to the CSC error probability.
    double csErrMult = 1.0;
    /// @brief SNR thresholds for adaptive symbol-width selection.
    LengthThresholds thresholds;
    /// @brief Device mining budget used to cap symbol width.
    DeviceBudget device;
    /// @brief Frame size in bits; zero treats the entire window as one frame.
    size_t frameBits = 0;
};

/// @brief Measured output and error statistics for one processed window.
struct WindowResult {
    /// @brief Number of original data bits.
    size_t origBits = 0;
    /// @brief Number of transmitted symbols, including the estimated preamble.
    size_t wireSymbols = 0;
    /// @brief Number of positional bit errors after decoding.
    size_t bitErrors = 0;
    /// @brief Measured mining duration in seconds.
    double miningSeconds = 0;
    /// @brief Estimated working-set size in bytes.
    size_t workingSetBytes = 0;
    /// @brief Input-symbol width or maximum greedy CSC length used.
    uint8_t maxLenUsed = 0;
    /// @brief Number of entries in the selected codebook or CSC set.
    size_t codebookEntries = 0;
    /// @brief Estimated literal-bit error probability.
    double pLit = 0;
    /// @brief Estimated channel SNR in decibels.
    double snrDb = 0;
};

/// @brief Nominal fraction of symbol slots available to non-VPPM methods.
/// Channel and modulation effects are supplied separately by the ns-3 VLC model.
double DataSymbolFraction(double dimming);

/// @brief Effective raw data-symbol rate for the selected physical modulation.
double ModulationSymbolRate(const std::string& method, double nominalSymbolRate, double dimming);

/// @brief Train, encode, transmit, decode, and measure one bit window.
WindowResult ProcessWindow(const ExperimentConfig& cfg, const Bits& train, const Bits& data,
                           const std::function<double()>& uniform);

} // namespace lifod

#endif
