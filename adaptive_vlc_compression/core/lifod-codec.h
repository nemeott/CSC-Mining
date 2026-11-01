/**
 * @file lifod-codec.h
 * @author Wyatt Cliff
 * @brief Public declarations for the LiFOD codecs and channel-error models.
 */

#ifndef LIFOD_CODEC_H
#define LIFOD_CODEC_H

#include "lifod-types.h"

#include <functional>

/**
 * @namespace lifod
 * Core types and algorithms for the LiFOD modulation scheme.
 */
namespace lifod
{

/// @brief Calculate the preamble size for a CSC set.
size_t PreambleBits(const std::vector<Csc>& set);

/// @brief Canonical Huffman codes and lengths for fixed-width input symbols.
struct HuffmanCodebook
{
    /// @brief Number of bits in each input symbol.
    uint8_t symbolWidth = 2;
    /// @brief Huffman code length for each symbol.
    std::vector<uint8_t> codeLengths;
    /// @brief Huffman code value for each symbol.
    std::vector<uint64_t> codes;
};

/// @brief Build a deterministic Huffman codebook from a training bit sequence.
HuffmanCodebook BuildHuffmanCodebook(const Bits& train, uint8_t symbolWidth);

/// @brief Calculate the preamble size for a Huffman codebook.
size_t HuffmanPreambleBits(const HuffmanCodebook& codebook);

/// @brief Encode fixed-width symbols, padding only the final partial symbol.
Bits HuffmanEncode(const Bits& bits, const HuffmanCodebook& codebook);

/// @brief Decode the requested bit count from a Huffman bitstream.
Bits HuffmanDecode(const Bits& encoded, const HuffmanCodebook& codebook, size_t originalBitCount);

/// @brief Independently flip encoded bits with the given probability.
Bits CorruptBits(const Bits& in, double p, const std::function<double()>& uniform);

/// @brief Calculate the maximum savings from non-overlapping CSC matches.
int64_t DpSavings(const Bits& bits, const std::vector<Csc>& set);

/// @brief Encode bits as an optimal sequence of literals and CSC tokens.
std::vector<Token> Encode(const Bits& bits, const std::vector<Csc>& set);

/// @brief Decode literal and CSC tokens into bits.
Bits Decode(const std::vector<Token>& tokens, const std::vector<Csc>& set);

/// @brief Apply independent literal-bit and CSC-symbol errors to a token sequence.
std::vector<Token> CorruptTokens(const std::vector<Token>& in, size_t setSize, double pLit, double pCsc, const std::function<double()>& uniform);

/// @brief Count positional errors, including missing or extra decoded bits.
size_t PositionalBitErrors(const Bits& original, const Bits& decoded);

} // namespace lifod

#endif
