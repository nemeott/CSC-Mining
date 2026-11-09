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

bool ParseMethod(const std::string& s, Method& out) {
    if (s == "ook") {
        out = Method::kOok;
    } else if (s == "greedy") {
        out = Method::kGreedy;
    } else if (s == "optimal") {
        out = Method::kOptimal;
    } else if (s == "proposed") {
        out = Method::kProposed;
    } else {
        return false;
    }
    return true;
}

std::string MethodName(Method m) {
    switch (m) {
        case Method::kOok:
            return "ook";
        case Method::kGreedy:
            return "greedy";
        case Method::kOptimal:
            return "optimal";
        case Method::kProposed:
            return "proposed";
    }
    return "?";
}

double DataSymbolFraction(double dimming) {
    // Calculate the fraction of data symbols based on the dimming level.
    return std::max(0.05, 1.0 - std::fabs((2.0 * dimming) - 1.0));
}

WindowResult ProcessWindow(const ExperimentConfig& cfg, const Bits& train, const Bits& data,
                           const std::function<double()>& uniform) {
    // Throw error if required channel parameters are missing.
    if (!cfg.channelBer || !cfg.channelSnrDb) {
        throw std::invalid_argument("ProcessWindow requires SNR and BER from the ns-3 VLC model");
    }

    // Literals defined
    WindowResult r;
    r.origBits = data.size();
    r.pLit = *cfg.channelBer;
    r.snrDb = *cfg.channelSnrDb;
    // CSC symbol errors are capped at one half; literal errors use the channel BER directly.
    const double pCsc = std::min(0.5, cfg.csErrMult * r.pLit);
    std::vector<Csc> set;
    HuffmanCodebook huffman;
    bool useHuffman = false;
    MinerParams mp = cfg.miner;

    // Select the appropriate method for processing the window.
    switch (cfg.method) {
        case Method::kOok:
            break;
        case Method::kGreedy: {
            MineResult m = GreedyMiner().Mine(train, mp);
            set = m.set;
            r.miningSeconds = m.miningSeconds;
            r.workingSetBytes = m.workingSetBytes;
            break;
        }
        case Method::kOptimal: {
            MineResult m = OptimalMiner().Mine(train, mp);
            set = m.set;
            r.miningSeconds = m.miningSeconds;
            r.workingSetBytes = m.workingSetBytes;
            break;
        }
        case Method::kProposed: {
            const uint8_t width = AdaptiveSymbolWidth(r.snrDb, cfg.thresholds, cfg.device, cfg.maxSymbolWidth);
            const auto start = std::chrono::steady_clock::now();
            huffman = BuildHuffmanCodebook(train, width);
            r.miningSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            r.workingSetBytes =
                huffman.codeLengths.size() * (sizeof(uint8_t) + sizeof(uint64_t) + 4 * sizeof(uint64_t));
            r.maxLenUsed = width;
            r.codebookEntries = huffman.codeLengths.size();
            useHuffman = true;
            break;
        }
    }

    // Update the result with the maximum length used and the number of codebook entries.
    if (!useHuffman) {
        r.maxLenUsed = (cfg.method == Method::kOok) ? 1 : mp.maxLen;
        r.codebookEntries = set.size();
    }

    // Each frame is independently encoded, corrupted, and decoded; zero means one whole window.
    const size_t frame = cfg.frameBits ? cfg.frameBits : std::max<size_t>(data.size(), 1);
    size_t wire = 0;
    size_t errors = 0;
    for (size_t off = 0; off < data.size(); off += frame) {
        const size_t end = std::min(off + frame, data.size());
        const Bits f(data.begin() + off, data.begin() + end);
        if (useHuffman) {
            const Bits encoded = HuffmanEncode(f, huffman);
            wire += encoded.size();
            const Bits received = CorruptBits(encoded, r.pLit, uniform);
            errors += PositionalBitErrors(f, HuffmanDecode(received, huffman, f.size()));
        } else {
            const std::vector<Token> tokens = Encode(f, set);
            wire += tokens.size();
            const std::vector<Token> rx = CorruptTokens(tokens, set.size(), r.pLit, pCsc, uniform);
            errors += PositionalBitErrors(f, Decode(rx, set));
        }
    }
    r.wireSymbols = wire + (useHuffman ? HuffmanPreambleBits(huffman) : PreambleBits(set));
    r.bitErrors = errors;
    return r;
}

} // namespace lifod
