#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace csc {

constexpr size_t BIT_PATTERN_MIN_LENGTH = 2;
constexpr size_t BIT_PATTERN_MAX_LEN = 6;
constexpr size_t NUM_BIT_PATTERNS = ((1 << (BIT_PATTERN_MAX_LEN + 1)) - (1 << BIT_PATTERN_MIN_LENGTH));

/// Get the index of a bit pattern in the bonus table based on its length and value.
inline size_t get_pattern_index(const size_t pattern_length, const size_t value) {
    return ((1 << pattern_length) - 4) + value;
}

/// Get the length of a bit pattern based on its index in the bonus table.
inline size_t get_pattern_length(const size_t bit_pattern_idx) {
    size_t bit_pattern_length = BIT_PATTERN_MIN_LENGTH;
    while (bit_pattern_idx >= get_pattern_index(bit_pattern_length + 1, 0)) {
        ++bit_pattern_length;
    }
    return bit_pattern_length;
}

// Get the value of a bit pattern based on its index in the bonus table.
inline size_t get_pattern_value(const size_t bit_pattern_idx) {
    size_t bit_pattern_length = get_pattern_length(bit_pattern_idx);
    return bit_pattern_idx - get_pattern_index(bit_pattern_length, 0); // Subtract base index to get the value
}

/// Get the string representation of a bit pattern based on its index in the bonus table.
std::string get_bit_pattern_string(size_t bit_pattern_idx);

using BonusTable = std::array<uint32_t, NUM_BIT_PATTERNS>;

struct Result {
    std::string pattern;
    uint32_t bonus;
    double ratio;

    Result(std::string p, uint32_t b, double r) : pattern{std::move(p)}, bonus{b}, ratio{r} {}
};

// Original paper's way to compute bonus bits for a segment.
void compute_bonus_bits_naive(const std::string& bit_segment, BonusTable& bonus_table);

// Original paper's way to mine the bit stream for CSCs.
std::vector<Result> mine_naive(const std::string& bit_stream, double threshold = 0.10);

} // namespace csc
