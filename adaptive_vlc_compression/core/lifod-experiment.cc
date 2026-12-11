/**
 * @file lifod-experiment.cc
 * @author Wyatt Cliff
 * @author Nathan Emeott
 * @brief Implementation of LiFOD window processing and method utilities.
 */

#include "lifod-experiment.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>

#include "lifod-codec.h"
#include "lifod-greedy-miner.h"
#include "lifod-optimal-miner.h"

namespace lifod {

bool ParseMethod(const std::string& method_string, Method& method) {
    if (method_string == "ook") {
        method = Method::kOok;
    } else if (method_string == "vppm") {
        method = Method::kVppm;
    } else if (method_string == "greedy") {
        method = Method::kGreedy;
    } else if (method_string == "optimal") {
        method = Method::kOptimal;
    } else if (method_string == "proposed") {
        method = Method::kProposed;
    } else {
        return false;
    }
    return true;
}

double DataSymbolFraction(double dimming_level) {
    // Sensitivity model: the configured duty fraction is the fraction of the
    // nominal symbol-rate budget available to non-VPPM methods.
    // The VPPM link bypasses this helper because VPPM encodes data in pulse position.
    return std::clamp(dimming_level, 0.05, 1.0);
}

double ModulationSymbolRate(const std::string& method, double nominalSymbolRate, double dimming) {
    if (method == "vppm") {
        // VPPM retains the nominal symbol-slot rate. Dimming changes pulse
        // placement and is represented separately as VLC BER, not as a slot
        // availability fraction.
        return nominalSymbolRate;
    }

    return nominalSymbolRate * DataSymbolFraction(dimming);
}

WindowResult ProcessWindow(const ExperimentConfig& config, const Bits& train, const Bits& data,
                           const std::function<double()>& uniform) {
    // Throw error if required channel parameters are missing.
    if (!config.channelBer || !config.channelSnrDb) {
        throw std::invalid_argument("ProcessWindow requires SNR and BER from the ns-3 VLC model");
    }

    // Literals defined
    WindowResult window_result;
    window_result.origBits = data.size();
    window_result.pLit = *config.channelBer;
    window_result.snrDb = *config.channelSnrDb;
    // CSC symbol errors are capped at one half; literal errors use the channel BER directly.
    const double pCsc = std::min(0.5, config.csErrMult * window_result.pLit);
    std::vector<Csc> set;
    HuffmanCodebook huffman;
    bool useHuffman = false;
    MinerParams params = config.miner;

    // Select the appropriate method for processing the window.
    switch (config.method) {
        case Method::kOok:
            break;
        case Method::kVppm:
            break;
        case Method::kGreedy: {
            MineResult result = GreedyMiner::Mine(train, params);
            set = result.set;
            window_result.miningSeconds = result.miningSeconds;
            window_result.workingSetBytes = result.workingSetBytes;
            break;
        }
        case Method::kOptimal: {
            params.adaptiveLength = true;
            params.snrDb = window_result.snrDb;
            params.thresholds = config.thresholds;
            params.device = config.device;
            MineResult result = OptimalMiner::Mine(train, params);
            set = result.set;
            window_result.maxLenUsed = result.maxLenUsed;
            window_result.miningSeconds = result.miningSeconds;
            window_result.workingSetBytes = result.workingSetBytes;
            break;
        }
        case Method::kProposed: {
            const uint8_t width =
                AdaptiveSymbolWidth(window_result.snrDb, config.thresholds, config.device, config.maxSymbolWidth, train.size());
            const auto start = std::chrono::steady_clock::now();
            huffman = BuildHuffmanCodebook(train, width);
            window_result.miningSeconds =
                std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            window_result.workingSetBytes =
                huffman.codeLengths.size() * (sizeof(uint8_t) + sizeof(uint64_t) + 4 * sizeof(uint64_t));
            window_result.maxLenUsed = width;
            window_result.codebookEntries = huffman.codeLengths.size();
            useHuffman = true;
            break;
        }
    }

    // Update the result with the maximum length used and the number of codebook entries.
    if (!useHuffman) {
        if (config.method != Method::kOptimal) {
            window_result.maxLenUsed =
                (config.method == Method::kOok || config.method == Method::kVppm) ? 1 : params.maxLen;
        }
        window_result.codebookEntries = set.size();
    }

    // Each frame is independently encoded, corrupted, and decoded; zero means one whole window.
    const size_t frame = config.frameBits ? config.frameBits : std::max<size_t>(data.size(), 1);
    size_t wire = 0;
    size_t errors = 0;
    for (size_t off = 0; off < data.size(); off += frame) {
        const size_t end = std::min(off + frame, data.size());
        const Bits f(data.begin() + off, data.begin() + end);
        if (useHuffman) {
            const Bits encoded = HuffmanEncode(f, huffman);
            wire += encoded.size();
            const Bits received = CorruptBits(encoded, window_result.pLit, uniform);
            errors += PositionalBitErrors(f, HuffmanDecode(received, huffman, f.size()));
        } else {
            const std::vector<Token> tokens = Encode(f, set);
            wire += tokens.size();
            const std::vector<Token> rx = CorruptTokens(tokens, set.size(), window_result.pLit, pCsc, uniform);
            errors += PositionalBitErrors(f, Decode(rx, set));
        }
    }
    window_result.wireSymbols = wire + (useHuffman ? HuffmanPreambleBits(huffman) : PreambleBits(set));
    window_result.bitErrors = errors;
    return window_result;
}

} // namespace lifod
