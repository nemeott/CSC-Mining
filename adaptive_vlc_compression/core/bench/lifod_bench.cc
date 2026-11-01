/**
 * @file lifod_bench.cc
 * @author Wyatt Cliff
 * @brief Standalone benchmark for compression methods over bit-window files.
 */

#include "lifod-experiment.h"

#include <sys/resource.h>

#include <cstdlib>
#include <iostream>
#include <random>
#include <sstream>

using namespace lifod;

static std::vector<std::string>
Split(const std::string& s, char sep)
{
    std::vector<std::string> out;
    std::stringstream ss(s);
    std::string item;
    while (std::getline(ss, item, sep))
    {
        if (!item.empty())
        {
            out.push_back(item);
        }
    }
    return out;
}

int
main(int argc, char** argv)
{
    std::string dataDir = "data/synth";
    std::string methods = "ook,greedy,proposed";
    std::string distances = "1,2,3,4,5,6";
    std::string train = "prev";
    uint64_t seed = 1;
    size_t maxWindows = 0;
    bool noHeader = false;
    ExperimentConfig base;

    for (int i = 1; i < argc; ++i)
    {
        std::string a = argv[i];
        auto val = [&](const char* name) -> std::string {
            const std::string key = std::string("--") + name + "=";
            if (a.rfind(key, 0) == 0)
            {
                return a.substr(key.size());
            }
            const std::string key2 = std::string("--") + name;
            if (a == key2 && i + 1 < argc)
            {
                return argv[++i];
            }
            return "\x01";
        };
        std::string v;
        if ((v = val("data")) != "\x01") dataDir = v;
        else if ((v = val("methods")) != "\x01") methods = v;
        else if ((v = val("distances")) != "\x01") distances = v;
        else if ((v = val("train")) != "\x01") train = v;
        else if ((v = val("seed")) != "\x01") seed = std::stoull(v);
        else if ((v = val("max-windows")) != "\x01") maxWindows = std::stoul(v);
        else if ((v = val("max-len")) != "\x01") base.miner.maxLen = std::stoi(v);
        else if ((v = val("max-symbol-width")) != "\x01") base.maxSymbolWidth = std::stoi(v);
        else if ((v = val("max-cscs")) != "\x01") base.miner.maxCscs = std::stoul(v);
        else if ((v = val("min-bonus")) != "\x01") base.miner.minBonusRatio = std::stod(v);
        else if ((v = val("frame-bits")) != "\x01") base.frameBits = std::stoul(v);
        else if ((v = val("dimming")) != "\x01") base.dimming = std::stod(v);
        else if ((v = val("cs-err-mult")) != "\x01") base.csErrMult = std::stod(v);
        else if ((v = val("snr-high")) != "\x01") base.thresholds.snrHighDb = std::stod(v);
        else if ((v = val("snr-mid")) != "\x01") base.thresholds.snrMidDb = std::stod(v);
        else if ((v = val("mining-budget-ms")) != "\x01") base.device.miningBudgetMs = std::stod(v);
        else if ((v = val("noise")) != "\x01") base.link.noiseStdA = std::stod(v);
        else if (a == "--no-header") noHeader = true;
        else
        {
            std::cerr << "unknown argument: " << a << "\n";
            return 2;
        }
    }
    std::vector<Bits> windows;
    for (const auto& f : ListBitsFiles(dataDir))
    {
        Bits b;
        if (!LoadBitsFile(f, b))
        {
            std::cerr << "failed to load bit window: " << f << "\n";
            return 1;
        }
        if (b.size() >= 16)
        {
            windows.push_back(std::move(b));
        }
        if (maxWindows && windows.size() >= maxWindows)
        {
            break;
        }
    }
    if (windows.empty())
    {
        std::cerr << "no *.bits or binary/hex-text *.txt windows found in " << dataDir
                  << " (run scripts/gen_synthetic.py or scripts/pcap_to_windows.py)\n";
        return 1;
    }

    if (!noHeader)
    {
        std::cout << "seed,method,distance_m,train,windows,orig_bits,wire_symbols,"
                     "throughput_gain,ber,mining_ms_mean,mem_bytes_max,avg_symbol_width,"
                     "avg_codebook_entries,"
                     "snr_db,rss_kb\n";
    }

    std::mt19937_64 rng(seed);
    std::uniform_real_distribution<double> uni(0.0, 1.0);
    auto uniform = [&]() { return uni(rng); };

    for (const auto& mname : Split(methods, ','))
    {
        Method m;
        if (!ParseMethod(mname, m))
        {
            std::cerr << "bad method: " << mname << "\n";
            return 2;
        }
        for (const auto& dstr : Split(distances, ','))
        {
            ExperimentConfig cfg = base;
            cfg.method = m;
            cfg.distanceM = std::stod(dstr);

            size_t orig = 0, wire = 0, err = 0, mem = 0, entries = 0, nwin = 0;
            double secs = 0, lenSum = 0, snr = 0;
            const bool prev = (train == "prev");
            for (size_t i = prev ? 1 : 0; i < windows.size(); ++i)
            {
                const Bits& tr = prev ? windows[i - 1] : windows[i];
                WindowResult r = ProcessWindow(cfg, tr, windows[i], uniform);
                orig += r.origBits;
                wire += r.wireSymbols;
                err += r.bitErrors;
                secs += r.miningSeconds;
                mem = std::max(mem, r.workingSetBytes);
                lenSum += r.maxLenUsed;
                entries += r.codebookEntries;
                snr = r.snrDb;
                ++nwin;
            }
            struct rusage ru;
            getrusage(RUSAGE_SELF, &ru);
            const double gain = wire ? static_cast<double>(orig) / wire - 1.0 : 0.0;
            std::cout << seed << "," << MethodName(m) << "," << cfg.distanceM << "," << train
                      << "," << nwin << "," << orig << "," << wire << "," << gain << ","
                      << (orig ? static_cast<double>(err) / orig : 0.0) << ","
                      << (nwin ? 1000.0 * secs / nwin : 0.0) << "," << mem << ","
                      << (nwin ? lenSum / nwin : 0.0) << ","
                      << (nwin ? static_cast<double>(entries) / nwin : 0.0) << "," << snr << ","
                      << ru.ru_maxrss << "\n";
        }
    }
    return 0;
}
