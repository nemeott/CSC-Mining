/**
 * @file lifod-compare.cc
 * @author Wyatt Cliff
 * @brief Run one LiFOD simulation configuration and print human-readable or CSV results.
 *
 * Example:
 *   ./ns3 run "lifod-compare --data=/workspace/data/synth --method=proposed --distance=4"
 */

#include <iomanip>
#include <iostream>

#include "ns3/command-line.h"
#include "ns3/core-module.h"
#include "ns3/lifod-link.h"

using namespace ns3;

namespace {

std::string FormatCount(uint64_t value) {
    // Add thousands separators for the human-readable summary without changing CSV values.
    const std::string digits = std::to_string(value);
    std::string formatted;
    formatted.reserve(digits.size() + digits.size() / 3);
    for (size_t i = 0; i < digits.size(); ++i) {
        if (i > 0 && (digits.size() - i) % 3 == 0) {
            formatted += ',';
        }
        formatted += digits[i];
    }
    return formatted;
}

std::string MethodLabel(const std::string& method) {
    // Keep machine-readable method names in options while showing descriptive labels to users.
    if (method == "ook") {
        return "OOK (uncompressed)";
    }
    if (method == "vppm") {
        return "VPPM (uncompressed)";
    }
    if (method == "greedy") {
        return "Greedy CSC (LIFOD baseline)";
    }
    if (method == "optimal") {
        return "Optimal CSC (proposed for research currently)";
    }
    if (method == "proposed") {
        return "Proposed (adaptive Huffman)";
    }
    return method;
}

} // namespace

int main(int argc, char* argv[]) {
    // Parse simulation options before constructing the link and loading its input windows.
    std::string dataDir = "data/synth";
    std::string method = "proposed";
    double distance = 3.0;
    double dimming = 0.5;
    double symbolRate = 400e3;
    double csErrMult = 1.0;
    double miningBudgetMs = 1e9;
    double miningTimeScale = 0.0;
    double snrHighDb = 12.0;
    double snrMidDb = 8.0;
    uint32_t maxLen = 6;
    uint32_t maxSymbolWidth = 6;
    uint32_t maxCscs = lifod::kHardMaxCscs;
    double minBonusRatio = 0.10;
    uint32_t maxWindows = 0;
    uint32_t frameBits = 0;
    uint32_t seed = 1;
    uint32_t run = 1;
    bool trainOnPrev = true;
    bool skipFirstWindow = false;
    bool header = false;
    std::string outputFormat = "human";

    CommandLine cmd(__FILE__);
    cmd.AddValue("data", "Directory with .bits or binary/hex-text .txt windows", dataDir);
    cmd.AddValue("method", "ook | vppm | greedy | optimal | proposed", method);
    cmd.AddValue("distance", "Distance (m)", distance);
    cmd.AddValue("dimming", "Dimming level (0,1]", dimming);
    cmd.AddValue("symbolRate", "Raw OOK symbol rate (symbols/s)", symbolRate);
    cmd.AddValue("csErrMult", "CSC symbol error multiplier", csErrMult);
    cmd.AddValue("miningBudgetMs", "Device mining budget (ms)", miningBudgetMs);
    cmd.AddValue("miningTimeScale", "Simulated delay per wall-clock mining second", miningTimeScale);
    cmd.AddValue("snrHighDb", "Proposed mode: SNR threshold for 6-bit input symbols", snrHighDb);
    cmd.AddValue("snrMidDb", "Proposed mode: SNR threshold for 4-bit input symbols", snrMidDb);
    cmd.AddValue("maxLen", "Max CSC length (2..6)", maxLen);
    cmd.AddValue("maxSymbolWidth", "Proposed Huffman input width cap (2/4/6)", maxSymbolWidth);
    cmd.AddValue("maxCscs", "Maximum CSC set size (default: all 124 patterns)", maxCscs);
    cmd.AddValue("minBonusRatio", "Minimum savings per mining round as a fraction of original input bits",
                 minBonusRatio);
    cmd.AddValue("maxWindows", "Use at most this many windows (0 = all)", maxWindows);
    cmd.AddValue("frameBits", "Resync granularity in original bits (0 = whole window)", frameBits);
    cmd.AddValue("trainOnPrev", "Mine on the previous window", trainOnPrev);
    cmd.AddValue("skipFirstWindow", "Use the first window only as training data", skipFirstWindow);
    cmd.AddValue("seed", "RNG seed", seed);
    cmd.AddValue("run", "RNG run number", run);
    cmd.AddValue("header", "Print CSV header", header);
    cmd.AddValue("format", "Output format: human or csv", outputFormat);
    cmd.Parse(argc, argv);
    NS_ABORT_MSG_IF(outputFormat != "human" && outputFormat != "csv", "format must be 'human' or 'csv'");

    RngSeedManager::SetSeed(seed);
    RngSeedManager::SetRun(run);

    // Discard very short windows, which are not useful for the compression comparison.
    std::vector<lifod::Bits> windows;
    for (const auto& f : lifod::ListBitsFiles(dataDir)) {
        lifod::Bits b;
        NS_ABORT_MSG_IF(!lifod::LoadBitsFile(f, b), "failed to load bit window " << f);
        if (b.size() >= 16) {
            windows.push_back(std::move(b));
        }
        if (maxWindows && windows.size() >= maxWindows) {
            break;
        }
    }
    NS_ABORT_MSG_IF(windows.empty(), "no valid bit windows in " << dataDir);

    // Copy command-line options into the ns-3 object through its public attributes.
    Ptr<LifodLink> link = CreateObject<LifodLink>();
    link->SetAttribute("Method", StringValue(method));
    link->SetAttribute("Distance", DoubleValue(distance));
    link->SetAttribute("Dimming", DoubleValue(dimming));
    link->SetAttribute("SymbolRate", DoubleValue(symbolRate));
    link->SetAttribute("CsErrorMultiplier", DoubleValue(csErrMult));
    link->SetAttribute("MiningBudgetMs", DoubleValue(miningBudgetMs));
    link->SetAttribute("MiningTimeScale", DoubleValue(miningTimeScale));
    link->SetAttribute("SnrHighDb", DoubleValue(snrHighDb));
    link->SetAttribute("SnrMidDb", DoubleValue(snrMidDb));
    link->SetAttribute("MaxLen", UintegerValue(maxLen));
    link->SetAttribute("MaxSymbolWidth", UintegerValue(maxSymbolWidth));
    link->SetAttribute("MaxCscs", UintegerValue(maxCscs));
    link->SetAttribute("MinBonusRatio", DoubleValue(minBonusRatio));
    link->SetAttribute("FrameBits", UintegerValue(frameBits));
    link->SetAttribute("TrainOnPrevious", BooleanValue(trainOnPrev));
    link->SetAttribute("SkipFirstWindow", BooleanValue(skipFirstWindow));
    link->SetWindows(std::move(windows));
    link->Start();

    Simulator::Run();
    Simulator::Destroy();

    // Render either a stable CSV record or a labeled summary after all events complete.
    if (outputFormat == "csv") {
        if (header) {
            std::cout << LifodLink::CsvHeader() << "\n";
        }
        std::cout << link->CsvRow() << "\n";
    } else {
        const auto& stats = link->GetStats();
        const double meanWidth = stats.windows ? stats.symbolWidthSum / stats.windows : 0.0;
        const double meanEntries = stats.windows ? stats.codebookEntrySum / stats.windows : 0.0;
        const double meanMiningMs = stats.windows ? 1000.0 * stats.miningSecondsTotal / stats.windows : 0.0;
        const double throughputKbps = link->ThroughputBps() / 1000.0;
        const double goodputKbps = link->GoodputBps() / 1000.0;

        std::cout << "\nLIFOD simulation results\n"
                  << "------------------------\n"
                  << "Method:                 " << MethodLabel(method) << "\n"
                  << "Link distance:          " << std::fixed << std::setprecision(2) << distance << " m\n"
                  << "Dimming:                " << std::setprecision(2) << dimming << "\n"
                  << "Windows processed:      " << FormatCount(stats.windows) << "\n"
                  << "Original data:          " << FormatCount(stats.origBits) << " bits\n"
                  << "Transmitted:            " << FormatCount(stats.wireSymbols) << " symbols\n"
                  << "Simulated time:         " << std::setprecision(3) << stats.elapsedS << " s\n"
                  << "Throughput:             " << std::setprecision(2) << throughputKbps << " kb/s\n"
                  << "Goodput:                " << goodputKbps << " kb/s\n"
                  << "Bit error rate (BER):   " << std::setprecision(6) << link->Ber() << "\n"
                  << "Mean mining time:       " << std::setprecision(3) << meanMiningMs << " ms/window\n"
                  << "Peak working memory:    " << FormatCount(stats.memBytesMax) << " bytes\n";
        if (method == "proposed") {
            std::cout << "Input symbol width:     " << std::setprecision(1) << meanWidth << " bits (mean)\n"
                      << "Huffman codebook size:  " << std::setprecision(1) << meanEntries << " entries (mean)\n";
        } else if (method == "greedy") {
            std::cout << "Maximum CSC length:     " << std::setprecision(1) << meanWidth << " bits (mean)\n"
                      << "CSC set size:           " << std::setprecision(1) << meanEntries << " codes (mean)\n";
        }
        std::cout << "Estimated link SNR:     " << std::setprecision(2) << stats.snrDb << " dB\n";
    }
    return 0;
}
