#include "csc_miner.h"

#include <cstddef>

namespace csc {

/// Get the string associated with an index into the bit patterns table.
std::string get_bit_pattern_string(const size_t bit_pattern_idx) {
    const size_t bit_pattern_length = get_pattern_length(bit_pattern_idx);
    const size_t bit_pattern_value = get_pattern_value(bit_pattern_idx);

    // Set the '1's in the string based on the pattern_value
    std::string bit_pattern_string(bit_pattern_length, '0'); // Initialize with '0's
    for (size_t bit_idx = 0; bit_idx < bit_pattern_length; ++bit_idx) {
        // If corresponding bit in pattern_value is 1, set character at that position to '1'
        if (bit_pattern_value & (1U << (bit_pattern_length - 1 - bit_idx))) {
            bit_pattern_string[bit_idx] = '1';
        }
    }

    return bit_pattern_string;
}

/// Compute the bonus bits for a given bit segment using a naive approach.
void compute_bonus_bits_naive(const std::string& bit_segment, BonusTable& bonus_table) {
    bonus_table.fill(0); // Reset bonus table for this segment

    for (size_t bit_pattern_idx = 0; bit_pattern_idx < NUM_BIT_PATTERNS; ++bit_pattern_idx) {
        const std::string bit_pattern = get_bit_pattern_string(bit_pattern_idx);
        const size_t bit_pattern_length = bit_pattern.size();

        size_t bit_idx = 0;
        while (bit_idx + bit_pattern_length <= bit_segment.size()) {
            // Check if the substring matches the bit pattern
            if (bit_segment.compare(bit_idx, bit_pattern_length, bit_pattern) == 0) {
                bonus_table[bit_pattern_idx] += bit_pattern_length - 1; // -1 since the CSC replacement takes up 1 bit
                bit_idx += bit_pattern_length; // Skip past the matched pattern to avoid overlapping matches
            } else {
                ++bit_idx;
            }
        }
    }
}

namespace {

/// Choose best bonus index for a given bonus table, or -1 if none. Ties broken by shorter pattern length, then value.
int choose_best_bonus_idx(const BonusTable& bonus_table) {
    int best_bonus_idx = -1;

    uint32_t previous_bonus = 0;
    for (size_t bit_pattern_idx = 0; bit_pattern_idx < NUM_BIT_PATTERNS; ++bit_pattern_idx) {
        // Ties broken by shorter pattern length and value (we iterate in order of increasing length and value)
        if (bonus_table[bit_pattern_idx] > previous_bonus) {
            previous_bonus = bonus_table[bit_pattern_idx];
            best_bonus_idx = bit_pattern_idx;
        }
    }

    return best_bonus_idx;
}

std::vector<std::string> split(const std::string& bit_segment, const std::string& bit_pattern) {
    std::vector<std::string> fragments;

    const size_t bit_pattern_length = bit_pattern.size();
    const size_t bit_segment_length = bit_segment.size();

    size_t bit_idx = 0;
    size_t fragment_start_idx = 0;
    while (bit_idx + bit_pattern_length <= bit_segment_length) {
        if (bit_segment.compare(bit_idx, bit_pattern_length, bit_pattern) == 0) {
            // TODO: This check needed?
            if (bit_idx > fragment_start_idx) {
                fragments.emplace_back(bit_segment.substr(fragment_start_idx, bit_idx - fragment_start_idx));
            }

            bit_idx += bit_pattern_length;
            fragment_start_idx = bit_idx;
        } else {
            ++bit_idx;
        }
    }

    // Add any remaining fragment after the last match
    if (fragment_start_idx < bit_segment_length) {
        fragments.emplace_back(bit_segment.substr(fragment_start_idx));
    }

    return fragments;
}

} // namespace

std::vector<Result> mine_naive(const std::string& bit_stream, double threshold) {
    std::vector<Result> results;
    std::vector<std::string> bit_stream_fragments;
    if (!bit_stream.empty()) {
        bit_stream_fragments.push_back(bit_stream); // Start with the full bit stream
    }

    BonusTable total;
    while (true) {
        total.fill(0); // Reset total bonus table for this round

        // Compute bonus table for each bit stream and accumulate into total (can't take patterns across fragments)
        for (const std::string& bit_stream_fragment : bit_stream_fragments) {
            BonusTable bonus_table; // TODO: Better to use shared and reset?
            compute_bonus_bits_naive(bit_stream_fragment, bonus_table);
            for (size_t i = 0; i < NUM_BIT_PATTERNS; ++i) {
                total[i] += bonus_table[i]; // TODO: std algo for this?
            }
        }

        // Find the best bonus pattern in the table (greedy choice)
        const int best_bonux_idx = choose_best_bonus_idx(total);
        if (best_bonux_idx < 0) {
            break; // Invalid index means no more bonus patterns available
        }
        const double ratio = static_cast<double>(total[best_bonux_idx]) / bit_stream.size(); // Bonus bits / total bits
        if (ratio < threshold) {
            break;
        }

        const std::string pattern = get_bit_pattern_string(best_bonux_idx);
        results.emplace_back(pattern, total[best_bonux_idx], ratio);

        std::vector<std::string> next_bit_stream_fragments;
        for (const std::string& bits : bit_stream_fragments) {
            for (std::string& fragment : split(bits, pattern)) {
                next_bit_stream_fragments.emplace_back(fragment);
            }
        }

        bit_stream_fragments.swap(next_bit_stream_fragments); // Swap vectors to avoid copying
    }

    return results;
}

} // namespace csc
