/**
 * @file lifod-types.h
 * @author Wyatt Cliff
 * @author Nathan Emeott
 * @brief Shared LiFOD bitstream and codeword types.
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

/**
 * @namespace lifod
 * Core types and algorithms for the LiFOD modulation scheme.
 */
namespace lifod {

/// @brief A bit sequence with one byte per bit, where each value is zero or one.
using Bits = std::vector<bool>;

/// @brief Shortest supported compensation symbol code length.
constexpr uint8_t kMinPatternLen = 2;
/// @brief Longest supported compensation symbol code length.
constexpr uint8_t kMaxPatternLen = 6;
/// @brief Number of distinct CSC patterns with lengths from two through six bits.
constexpr size_t kHardMaxCscs = (1U << (kMaxPatternLen + 1)) - (1U << kMinPatternLen);

/// @brief A compensation symbol code replacing a bit pattern, most-significant bit first.
struct Csc {
    /// @brief Number of bits represented by this code.
    uint8_t len;
    /// @brief Bit pattern represented by this code.
    uint8_t value;
    /// @brief Compare two compensation symbol codes.
    bool operator==(const Csc& other) const;
};

/// @brief A transmitted literal bit or an index into a CSC set.
struct Token {
    /// @brief CSC index, or -1 when this token is a literal bit.
    int16_t csc;
    /// @brief Literal bit value, used when csc is -1.
    uint8_t bit;
};

/// @brief Convert bytes to bits in most-significant-bit-first order.
Bits BytesToBits(const std::vector<uint8_t>& bytes);
/// @brief Load a raw-byte bit file or a text file containing binary or hexadecimal data.
bool LoadBitsFile(const std::string& path, Bits& out);
/// @brief List supported bit-window files in a directory in sorted order.
std::vector<std::string> ListBitsFiles(const std::string& dir);

} // namespace lifod
