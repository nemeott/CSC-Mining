/**
 * @file test_core.cc
 * @author Wyatt Cliff
 * @brief Dependency-free tests for the LiFOD core library.
 */

#include "lifod-codec.h"
#include "lifod-experiment.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>

using namespace lifod;

static int g_fail = 0;
#define CHECK(...)                                                                             \
    do                                                                                         \
    {                                                                                          \
        if (!(__VA_ARGS__))                                                                    \
        {                                                                                      \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #__VA_ARGS__);                 \
            ++g_fail;                                                                          \
        }                                                                                      \
    } while (0)

static Bits
RandomBits(std::mt19937_64& rng, size_t n, double pOne = 0.5)
{
    std::bernoulli_distribution d(pOne);
    Bits b(n);
    for (auto& x : b)
    {
        x = d(rng);
    }
    return b;
}

static Bits
StructuredBits(std::mt19937_64& rng, size_t n)
{
    static const uint8_t motifs[][6] = {{1, 1, 0, 1, 0, 0}, {0, 0, 0, 0, 0, 0}, {1, 0, 1, 0, 1, 0}};
    Bits b;
    while (b.size() < n)
    {
        const int r = static_cast<int>(rng() % 10);
        if (r < 6)
        {
            const auto& m = motifs[rng() % 3];
            b.insert(b.end(), m, m + 6);
        }
        else
        {
            b.push_back(rng() & 1);
        }
    }
    b.resize(n);
    return b;
}

static int
BruteSavings(const Bits& b, size_t i, const std::vector<Csc>& set)
{
    if (i >= b.size())
    {
        return 0;
    }
    int best = BruteSavings(b, i + 1, set);
    for (const Csc& c : set)
    {
        if (i + c.len <= b.size())
        {
            unsigned v = 0;
            for (uint8_t k = 0; k < c.len; ++k)
            {
                v = (v << 1) | b[i + k];
            }
            if (v == c.value)
            {
                best = std::max(best, c.len - 1 + BruteSavings(b, i + c.len, set));
            }
        }
    }
    return best;
}

int
main()
{
    std::mt19937_64 rng(42);

    // --- CSC codec and DP savings remain available for the greedy baseline ---
    for (int trial = 0; trial < 20; ++trial)
    {
        Bits b = StructuredBits(rng, 4000);
        MineResult mined = GreedyMiner().Mine(b, MinerParams());
        const auto tokens = Encode(b, mined.set);
        CHECK(Decode(tokens, mined.set) == b);
        CHECK(static_cast<int64_t>(b.size() - tokens.size()) == DpSavings(b, mined.set));
    }

    for (int trial = 0; trial < 200; ++trial)
    {
        Bits b = RandomBits(rng, 14, 0.4);
        std::vector<Csc> set;
        const int k = 1 + static_cast<int>(rng() % 4);
        for (int i = 0; i < k; ++i)
        {
            const uint8_t len = 2 + rng() % 4;
            set.push_back({len, static_cast<uint8_t>(rng() % (1u << len))});
        }
        CHECK(DpSavings(b, set) == BruteSavings(b, 0, set));
    }

    // --- Huffman round trips for each supported adaptive symbol width ---
    for (uint8_t width : {uint8_t{2}, uint8_t{4}, uint8_t{6}})
    {
        Bits train = StructuredBits(rng, 4093);
        Bits data = RandomBits(rng, 1003);
        const HuffmanCodebook book = BuildHuffmanCodebook(train, width);
        const Bits encoded = HuffmanEncode(data, book);
        CHECK(HuffmanDecode(encoded, book, data.size()) == data);
        CHECK(book.codeLengths.size() == (size_t{1} << width));
        CHECK(HuffmanPreambleBits(book) > book.codeLengths.size());

        std::uniform_real_distribution<double> u(0, 1);
        auto noError = []() { return 1.0; };
        CHECK(HuffmanDecode(CorruptBits(encoded, 0, noError), book, data.size()) == data);
        auto alwaysError = []() { return 0.0; };
        CHECK(PositionalBitErrors(data,
                                  HuffmanDecode(CorruptBits(encoded, 1, alwaysError), book, data.size())) >
              0);
    }

    // A highly skewed 2-bit alphabet should benefit from Huffman coding.
    {
        Bits skewed;
        for (int i = 0; i < 500; ++i)
        {
            skewed.insert(skewed.end(), {0, 0});
        }
        for (int i = 0; i < 20; ++i)
        {
            skewed.insert(skewed.end(), {0, 1, 1, 0, 1, 1});
        }
        const HuffmanCodebook book = BuildHuffmanCodebook(skewed, 2);
        CHECK(HuffmanEncode(skewed, book).size() < skewed.size());
    }

    // --- textual traces accept binary or hexadecimal digits ---
    {
        const auto name = "lifod-bits-" +
                          std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
        const auto dir = std::filesystem::temp_directory_path() / name;
        std::filesystem::create_directory(dir);
        const auto path = dir / "window.txt";
        {
            std::ofstream out(path);
            out << "1010 001\n11\r\n";
        }
        Bits loaded;
        CHECK(LoadBitsFile(path.string(), loaded));
        CHECK((loaded == Bits{1, 0, 1, 0, 0, 0, 1, 1, 1}));
        const auto listed = ListBitsFiles(dir.string());
        CHECK(listed.size() == 1 && listed.front() == path.string());
        ExperimentConfig cfg;
        cfg.method = Method::kProposed;
        auto noError = []() { return 1.0; };
        CHECK(ProcessWindow(cfg, loaded, loaded, noError).origBits == loaded.size());
        {
            std::ofstream out(path);
            out << "0xDE AD ff 0X01";
        }
        CHECK(LoadBitsFile(path.string(), loaded));
        CHECK((loaded == Bits{1, 1, 0, 1, 1, 1, 1, 0,
                              1, 0, 1, 0, 1, 1, 0, 1,
                              1, 1, 1, 1, 1, 1, 1, 1,
                              0, 0, 0, 0, 0, 0, 0, 1}));
        {
            std::ofstream out(path);
            out << "0x1234";
        }
        CHECK(LoadBitsFile(path.string(), loaded));
        CHECK((loaded == Bits{0, 0, 0, 1, 0, 0, 1, 0,
                              0, 0, 1, 1, 0, 1, 0, 0}));
        {
            std::ofstream out(path);
            out << "44\t0\t0\t0\t90\t0\t0\t0\t3a\t8\t0c\tff\n";
        }
        CHECK(LoadBitsFile(path.string(), loaded));
        CHECK(loaded == BytesToBits({0x44, 0x00, 0x00, 0x00, 0x90, 0x00,
                                     0x00, 0x00, 0x3a, 0x08, 0x0c, 0xff}));
        {
            std::ofstream out(path);
            out << "1234";
        }
        CHECK(LoadBitsFile(path.string(), loaded));
        CHECK((loaded == Bits{0, 0, 0, 1, 0, 0, 1, 0,
                              0, 0, 1, 1, 0, 1, 0, 0}));
        {
            std::ofstream out(path);
            out << "101x";
        }
        CHECK(!LoadBitsFile(path.string(), loaded));
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
    }

    // --- channel model and adaptive width controller ---
    {
        CHECK(std::fabs(QFunc(0.0) - 0.5) < 1e-12);
        VlcLinkParams lp;
        double last = -1;
        for (double d = 0.5; d <= 8; d += 0.5)
        {
            const double ber = OokBer(lp, d);
            CHECK(ber >= last - 1e-15);
            last = ber;
        }
        CHECK(OokBer(lp, 0.5) < 1e-9);
        CHECK(OokBer(lp, 8.0) > 0.1);

        LengthThresholds thr;
        DeviceBudget dev;
        uint8_t prev = 0;
        for (double snr = -5; snr <= 25; snr += 1)
        {
            const uint8_t width = AdaptiveSymbolWidth(snr, thr, dev, 6);
            CHECK(width >= prev);
            CHECK(width == 2 || width == 4 || width == 6);
            prev = width;
        }
        dev.miningBudgetMs = 0.1;
        CHECK(AdaptiveSymbolWidth(30, thr, dev, 6) < 6);
        CHECK(AdaptiveSymbolWidth(30, thr, DeviceBudget(), 5) == 4);
    }

    // --- method names and end-to-end processing ---
    {
        const GreedyMiner greedyMiner;
        const CscMiner& miner = greedyMiner;
        CHECK(miner.Name() == "greedy");
        CHECK(miner.Mine({}, MinerParams()).rounds == 0);
        CHECK((Csc{2, 1} == Csc{2, 1}));

        Method method;
        CHECK(ParseMethod("proposed", method));
        CHECK(MethodName(method) == "proposed");
        CHECK(!ParseMethod("trie", method));

        Bits b = StructuredBits(rng, 8000);
        ExperimentConfig cfg;
        cfg.method = Method::kOok;
        cfg.distanceM = 1.0;
        auto noError = []() { return 1.0; };
        WindowResult ook = ProcessWindow(cfg, b, b, noError);
        CHECK(ook.wireSymbols == b.size());
        CHECK(ook.bitErrors == 0);

        cfg.method = Method::kProposed;
        cfg.distanceM = 1.0;
        WindowResult strong = ProcessWindow(cfg, b, b, noError);
        CHECK(strong.maxLenUsed == 6);
        CHECK(strong.codebookEntries == 64);
        CHECK(strong.bitErrors == 0);
        cfg.distanceM = 6.0;
        WindowResult weak = ProcessWindow(cfg, b, b, noError);
        CHECK(weak.maxLenUsed == 2);
        CHECK(weak.codebookEntries == 4);
    }

    if (g_fail == 0)
    {
        std::printf("all core tests passed\n");
        return 0;
    }
    std::printf("%d check(s) failed\n", g_fail);
    return 1;
}
