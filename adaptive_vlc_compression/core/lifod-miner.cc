/**
 * @file lifod-miner.cc
 * @author Nathan Emeott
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

double elapsed_seconds(Clock::time_point start_time)
{
    return std::chrono::duration<double>(Clock::now() - start_time).count();
}

unsigned get_bit_pattern_value(const Bits& bit_stream, size_t bit_idx, uint8_t bit_pattern_length)
{
    unsigned bit_pattern_value = 0;
    for (uint8_t pattern_bit_idx = 0; pattern_bit_idx < bit_pattern_length; ++pattern_bit_idx)
    {
        bit_pattern_value = (bit_pattern_value << 1) | bit_stream[bit_idx + pattern_bit_idx];
    }
    return bit_pattern_value;
}

uint8_t clamp_pattern_length(uint8_t bit_pattern_length)
{
    return std::min<uint8_t>(std::max<uint8_t>(bit_pattern_length, kMinPatternLen),kMaxPatternLen);
}

}

CscMiner::~CscMiner() = default;

MineResult GreedyMiner::Mine(const Bits& bits, const MinerParams& p) const
{
    const auto start_time = Clock::now();
    MineResult results;

    struct BitStreamFragment
    {
        size_t start_idx;
        size_t end_idx;
    };
    // Start with the full bit stream; each round splits fragments around selected matches.
    std::vector<BitStreamFragment> bit_stream_fragments;
    if (!bits.empty())
    {
        bit_stream_fragments.push_back({0, bits.size()});
    }
    size_t peak_fragment_count = bit_stream_fragments.size();
    const uint8_t max_pattern_length = clamp_pattern_length(p.maxLen);
    const size_t max_csc_count = std::min(p.maxCscs, kHardMaxCscs);

    // Repeatedly compute bonuses, choose the best pattern, and split the fragments.
    while (results.set.size() < max_csc_count && !bit_stream_fragments.empty())
    {
        // Reset the total bonus table for this round.
        std::vector<uint64_t> total_bonus(static_cast<size_t>(max_pattern_length + 1) * 64, 0);
        for (const BitStreamFragment& bit_stream_fragment : bit_stream_fragments)
        {
            // Count non-overlapping matches within each fragment; matches cannot cross fragments.
            std::vector<uint32_t> match_count(total_bonus.size(), 0);
            for (uint8_t bit_pattern_length = kMinPatternLen; bit_pattern_length <= max_pattern_length; ++bit_pattern_length)
            {
                if (bit_stream_fragment.end_idx - bit_stream_fragment.start_idx < bit_pattern_length)
                {
                    continue;
                }

                size_t next_free[64];
                const unsigned pattern_count = 1u << bit_pattern_length;
                for (unsigned bit_pattern_value = 0; bit_pattern_value < pattern_count; ++bit_pattern_value)
                {
                    next_free[bit_pattern_value] = bit_stream_fragment.start_idx;
                }

                for (size_t bit_idx = bit_stream_fragment.start_idx; bit_idx + bit_pattern_length <= bit_stream_fragment.end_idx; ++bit_idx)
                {
                    const unsigned bit_pattern_value = get_bit_pattern_value(bits, bit_idx, bit_pattern_length);
                    if (bit_idx >= next_free[bit_pattern_value])
                    {
                        ++match_count[bit_pattern_length * 64 + bit_pattern_value];
                        next_free[bit_pattern_value] = bit_idx + bit_pattern_length;
                    }
                }
            }

            for (uint8_t bit_pattern_length = kMinPatternLen; bit_pattern_length <= max_pattern_length; ++bit_pattern_length)
            {
                for (unsigned bit_pattern_value = 0; bit_pattern_value < (1u << bit_pattern_length); ++bit_pattern_value)
                {
                    const size_t pattern_idx = bit_pattern_length * 64 + bit_pattern_value;
                    total_bonus[pattern_idx] += static_cast<uint64_t>(match_count[pattern_idx]) * (bit_pattern_length - 1);
                }
            }
        }

        // Find the best bonus pattern; iteration order breaks ties by length, then value.
        uint64_t best_bonus = 0;
        uint8_t best_pattern_length = 0;
        unsigned best_pattern_value = 0;
        for (uint8_t bit_pattern_length = kMinPatternLen; bit_pattern_length <= max_pattern_length; ++bit_pattern_length)
        {
            for (unsigned bit_pattern_value = 0; bit_pattern_value < (1u << bit_pattern_length); ++bit_pattern_value)
            {
                const uint64_t pattern_bonus = total_bonus[bit_pattern_length * 64 + bit_pattern_value];
                if (pattern_bonus > best_bonus)
                {
                    best_bonus = pattern_bonus;
                    best_pattern_length = bit_pattern_length;
                    best_pattern_value = bit_pattern_value;
                }
            }
        }

        // Compare bonus bits against the original stream length, as in mine_naive().
        if (best_bonus == 0 || static_cast<double>(best_bonus) / bits.size() < p.minBonusRatio)
        {
            break;
        }
        results.set.push_back({best_pattern_length, static_cast<uint8_t>(best_pattern_value)});
        ++results.rounds;

        // Split fragments around each match so later rounds cannot reuse matched bits.
        std::vector<BitStreamFragment> next_bit_stream_fragments;
        for (const BitStreamFragment& bit_stream_fragment : bit_stream_fragments)
        {
            size_t fragment_start_idx = bit_stream_fragment.start_idx;
            size_t bit_idx = bit_stream_fragment.start_idx;
            while (bit_idx + best_pattern_length <= bit_stream_fragment.end_idx)
            {
                if (get_bit_pattern_value(bits, bit_idx, best_pattern_length) ==
                    best_pattern_value)
                {
                    if (bit_idx > fragment_start_idx)
                    {
                        next_bit_stream_fragments.push_back({fragment_start_idx, bit_idx});
                    }
                    bit_idx += best_pattern_length;
                    fragment_start_idx = bit_idx;
                }
                else
                {
                    ++bit_idx;
                }
            }
            if (fragment_start_idx < bit_stream_fragment.end_idx)
            {
                next_bit_stream_fragments.push_back({fragment_start_idx, bit_stream_fragment.end_idx});
            }
        }
        bit_stream_fragments.swap(next_bit_stream_fragments);
        peak_fragment_count = std::max(peak_fragment_count, bit_stream_fragments.size());
    }

    // Record the peak memory usage and total mining time.
    results.workingSetBytes = peak_fragment_count * sizeof(BitStreamFragment) + 7 * 64 * sizeof(uint32_t);
    results.miningSeconds = elapsed_seconds(start_time);
    return results;
}

std::string GreedyMiner::Name() const
{
    return "greedy";
}

}
