/**
 * @file lifod-miner.cc
 * @author Wyatt Cliff
 * @brief Implementations for LiFOD compensation-symbol miners.
 */

#include "lifod-miner.h"

#include <algorithm>
#include <chrono>

namespace lifod
{
namespace
{

using Clock = std::chrono::steady_clock;

double Since(Clock::time_point t0)
{
    return std::chrono::duration<double>(Clock::now() - t0).count();
}

inline unsigned ValueAt(const Bits& b, size_t pos, uint8_t len)
{
    unsigned v = 0;
    for (uint8_t k = 0; k < len; ++k)
    {
        v = (v << 1) | b[pos + k];
    }
    return v;
}

uint8_t ClampLen(uint8_t len)
{
    return std::min<uint8_t>(std::max<uint8_t>(len, kMinPatternLen), kMaxPatternLen);
}

}

CscMiner::~CscMiner() = default;

MineResult GreedyMiner::Mine(const Bits& bits, const MinerParams& p) const
{
    const auto t0 = Clock::now();
    MineResult r;

    struct Seg
    {
        size_t b;
        size_t e;
    };
    // Each segment contains bits not consumed by previously selected CSC matches.
    std::vector<Seg> segs;
    if (bits.size() >= 2)
    {
        segs.push_back({0, bits.size()});
    }
    size_t peakSegs = segs.size();
    const uint8_t maxLen = ClampLen(p.maxLen);
    const size_t maxCscs = std::min(p.maxCscs, kHardMaxCscs);

    // Main greedy mining loop: repeatedly find the best CSC pattern and update segments.
    while (r.set.size() < maxCscs && !segs.empty())
    {
        size_t total = 0;
        for (const Seg& s : segs)
        {
            total += s.e - s.b;
        }
        if (total < 2)
        {
            break;
        }

        // Count non-overlapping occurrences of each candidate pattern within the current segments.
        std::vector<uint32_t> cnt(static_cast<size_t>(maxLen + 1) * 64, 0);
        size_t nextFree[64];
        for (const Seg& s : segs)
        {
            for (uint8_t len = kMinPatternLen; len <= maxLen; ++len)
            {
                if (s.e - s.b < len)
                {
                    continue;
                }
                const unsigned nv = 1u << len;
                for (unsigned v = 0; v < nv; ++v)
                {
                    nextFree[v] = s.b;
                }
                // nextFree counts only non-overlapping occurrences of each candidate pattern.
                for (size_t i = s.b; i + len <= s.e; ++i)
                {
                    const unsigned v = ValueAt(bits, i, len);
                    if (i >= nextFree[v])
                    {
                        ++cnt[len * 64 + v];
                        nextFree[v] = i + len;
                    }
                }
            }
        }

        // Select the candidate with the greatest total savings over the remaining segments.
        uint64_t bestBonus = 0;
        int bl = 0;
        int bv = 0;
        for (uint8_t len = kMinPatternLen; len <= maxLen; ++len)
        {
            for (unsigned v = 0; v < (1u << len); ++v)
            {
                const uint64_t bonus = static_cast<uint64_t>(cnt[len * 64 + v]) * (len - 1);
                if (bonus > bestBonus)
                {
                    bestBonus = bonus;
                    bl = len;
                    bv = static_cast<int>(v);
                }
            }
        }

        if (bestBonus == 0 || static_cast<double>(bestBonus) / bits.size() < p.minBonusRatio)
        {
            break;
        }
        r.set.push_back({static_cast<uint8_t>(bl), static_cast<uint8_t>(bv)});
        ++r.rounds;

        // Split segments around chosen matches so later rounds cannot reuse their bits.
        std::vector<Seg> next;
        for (const Seg& s : segs)
        {
            size_t start = s.b;
            size_t i = s.b;
            while (i + bl <= s.e)
            {
                if (ValueAt(bits, i, static_cast<uint8_t>(bl)) == static_cast<unsigned>(bv))
                {
                    if (i - start >= 2)
                    {
                        next.push_back({start, i});
                    }
                    i += bl;
                    start = i;
                }
                else
                {
                    ++i;
                }
            }
            if (s.e - start >= 2)
            {
                next.push_back({start, s.e});
            }
        }
        segs.swap(next);
        peakSegs = std::max(peakSegs, segs.size());
    }

    // Record the peak memory usage and total mining time.
    r.workingSetBytes = peakSegs * sizeof(Seg) + 7 * 64 * sizeof(uint32_t);
    r.miningSeconds = Since(t0);
    return r;
}

std::string GreedyMiner::Name() const
{
    return "greedy";
}

}
