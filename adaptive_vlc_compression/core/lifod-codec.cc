/**
 * @file lifod-codec.cc
 * @author Wyatt Cliff
 * @brief Implementations for the LiFOD codecs and channel-error models.
 */

#include "lifod-codec.h"

#include <algorithm>
#include <queue>

namespace lifod
{

size_t PreambleBits(const std::vector<Csc>& set)
{
    if (set.empty())
    {
        return 0;
    }
    return 8 + set.size() * 9;
}

HuffmanCodebook BuildHuffmanCodebook(const Bits& train, uint8_t symbolWidth)
{
    // Literals defined here
    symbolWidth = std::min<uint8_t>(std::max<uint8_t>(symbolWidth, kMinPatternLen), kMaxPatternLen);
    const size_t symbolCount = size_t{1} << symbolWidth;
    // A unit pseudocount gives unseen symbols a code so every input remains encodable.
    std::vector<uint64_t> frequencies(symbolCount, 1);
    // Count the frequency of each symbol in the training data.
    for (size_t pos = 0; pos < train.size(); pos += symbolWidth)
    {
        unsigned value = 0;
        const size_t end = std::min(pos + symbolWidth, train.size());
        for (size_t i = pos; i < end; ++i)
        {
            value = (value << 1) | (train[i] & 1);
        }
        for (size_t i = end - pos; i < symbolWidth; ++i)
        {
            value <<= 1;
        }
        ++frequencies[value];
    }

    struct Node
    {
        uint64_t frequency;
        int left;
        int right;
        int symbol;
    };
    struct Entry
    {
        uint64_t frequency;
        int node;
        bool operator>(const Entry& other) const
        {
            return frequency != other.frequency ? frequency > other.frequency : node > other.node;
        }
    };
    // Reserve memory for the Huffman tree nodes to avoid reallocations.
    std::vector<Node> nodes;
    nodes.reserve(symbolCount * 2 - 1);
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> queue;
    // Initialize the Huffman tree with leaf nodes for each symbol.
    for (size_t symbol = 0; symbol < symbolCount; ++symbol)
    {
        const int node = static_cast<int>(nodes.size());
        nodes.push_back({frequencies[symbol], -1, -1, static_cast<int>(symbol)});
        queue.push({frequencies[symbol], node});
    }
    // Build the Huffman tree by repeatedly combining the two least frequent nodes.
    while (queue.size() > 1)
    {
        const Entry left = queue.top();
        queue.pop();
        const Entry right = queue.top();
        queue.pop();
        const int node = static_cast<int>(nodes.size());
        nodes.push_back({left.frequency + right.frequency, left.node, right.node, -1});
        queue.push({nodes.back().frequency, node});
    }

    // Initialize the Huffman codebook structure.
    HuffmanCodebook book;
    book.symbolWidth = symbolWidth;
    book.codeLengths.assign(symbolCount, 0);
    book.codes.assign(symbolCount, 0);
    std::vector<std::pair<int, uint8_t>> stack = {{queue.top().node, 0}};
    // Traverse the Huffman tree to assign code lengths to each symbol.
    while (!stack.empty())
    {
        const auto [node, depth] = stack.back();
        stack.pop_back();
        if (nodes[node].symbol >= 0)
        {
            book.codeLengths[nodes[node].symbol] = depth;
        }
        else
        {
            stack.push_back({nodes[node].left, static_cast<uint8_t>(depth + 1)});
            stack.push_back({nodes[node].right, static_cast<uint8_t>(depth + 1)});
        }
    }

    // Canonical assignment makes codes deterministic for equal-frequency training data.
    // This ensures that the codes are consistent and can be reconstructed from the code lengths alone.
    std::vector<size_t> order(symbolCount);
    for (size_t i = 0; i < symbolCount; ++i)
    {
        order[i] = i;
    }
    // Sort the symbols by their code lengths to prepare for canonical code assignment. O(nlogn)
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return book.codeLengths[a] != book.codeLengths[b] ? book.codeLengths[a] < book.codeLengths[b] : a < b;});
    uint64_t code = 0;
    uint8_t previousLength = book.codeLengths[order.front()];
    // Assign canonical codes to each symbol based on the sorted order and code lengths.
    for (size_t symbol : order)
    {
        const uint8_t length = book.codeLengths[symbol];
        code <<= length - previousLength;
        book.codes[symbol] = code++;
        previousLength = length;
    }
    return book;
}

size_t HuffmanPreambleBits(const HuffmanCodebook& codebook)
{
    return 3 + codebook.codeLengths.size() * 6 + 64;
}

Bits HuffmanEncode(const Bits& bits, const HuffmanCodebook& codebook)
{
    Bits encoded;
    const uint8_t width = codebook.symbolWidth;
    // Process the input bits in chunks of the specified symbol width.
    for (size_t pos = 0; pos < bits.size(); pos += width)
    {
        unsigned symbol = 0;
        const size_t end = std::min(pos + width, bits.size());
        for (size_t i = pos; i < end; ++i)
        {
            symbol = (symbol << 1) | (bits[i] & 1);
        }
        for (size_t i = end - pos; i < width; ++i)
        {
            symbol <<= 1;
        }
        const uint8_t length = codebook.codeLengths[symbol];
        for (int bit = length - 1; bit >= 0; --bit)
        {
            encoded.push_back((codebook.codes[symbol] >> bit) & 1);
        }
    }
    return encoded;
}

Bits HuffmanDecode(const Bits& encoded, const HuffmanCodebook& codebook, size_t originalBitCount)
{
    struct DecodeNode
    {
        int child[2] = {-1, -1};
        int symbol = -1;
    };
    std::vector<DecodeNode> tree(1);
    // Initialize the root node of the Huffman decoding tree.
    for (size_t symbol = 0; symbol < codebook.codes.size(); ++symbol)
    {
        int node = 0;
        const uint8_t length = codebook.codeLengths[symbol];
        for (int bit = length - 1; bit >= 0; --bit)
        {
            const int direction = (codebook.codes[symbol] >> bit) & 1;
            if (tree[node].child[direction] < 0)
            {
                tree[node].child[direction] = static_cast<int>(tree.size());
                tree.emplace_back();
            }
            node = tree[node].child[direction];
        }
        tree[node].symbol = static_cast<int>(symbol);
    }

    // Rebuild the prefix tree from the transmitted codebook; malformed tails are zero-filled below.
    const size_t width = codebook.symbolWidth;
    const size_t expectedSymbols = (originalBitCount + width - 1) / width;
    Bits decoded;
    decoded.reserve(expectedSymbols * width);
    int node = 0;
    size_t symbols = 0;
    for (uint8_t bit : encoded)
    {
        node = tree[node].child[bit & 1];
        if (node < 0)
        {
            break;
        }
        if (tree[node].symbol >= 0)
        {
            const unsigned symbol = static_cast<unsigned>(tree[node].symbol);
            for (int k = width - 1; k >= 0; --k)
            {
                decoded.push_back((symbol >> k) & 1);
            }
            ++symbols;
            if (symbols == expectedSymbols)
            {
                break;
            }
            node = 0;
        }
    }
    decoded.resize(originalBitCount, 0);
    return decoded;
}

Bits CorruptBits(const Bits& in, double p, const std::function<double()>& uniform)
{
    Bits out = in;
    // Apply bit errors with the given probability using the uniform random function.
    for (uint8_t& bit : out)
    {
        if (p > 0 && uniform() < p)
        {
            bit ^= 1;
        }
    }
    return out;
}

std::vector<Token> Encode(const Bits& b, const std::vector<Csc>& set)
{
    // Record the best final token at each prefix, then walk choices backward to reconstruct it.
    const size_t n = b.size();
    std::vector<int32_t> dp(n + 1, 0);
    std::vector<int8_t> choice(n + 1, -1);
    unsigned w = 0;
    // Iterate over the input bits to build the dynamic programming table for encoding.
    for (size_t i = 1; i <= n; ++i)
    {
        w = ((w << 1) | b[i - 1]) & 0x3F;
        int32_t best = dp[i - 1];
        for (size_t k = 0; k < set.size(); ++k)
        {
            const Csc& c = set[k];
            if (i >= c.len && (w & ((1u << c.len) - 1)) == c.value)
            {
                const int32_t v = dp[i - c.len] + c.len - 1;
                if (v > best)
                {
                    best = v;
                    choice[i] = static_cast<int8_t>(k);
                }            }
        }
        dp[i] = best;
    }
    // Reserve memory for the reversed token sequence to avoid reallocations.
    std::vector<Token> rev;
    rev.reserve(n);
    size_t i = n;
    // Reconstruct the token sequence by walking the dynamic programming table backward.
    while (i > 0)
    {
        const int c = choice[i];
        if (c < 0)
        {
            rev.push_back({-1, b[i - 1]});
            --i;
        }
        else
        {
            rev.push_back({static_cast<int16_t>(c), 0});
            i -= set[c].len;
        }
    }
    std::reverse(rev.begin(), rev.end());
    return rev;
}

Bits Decode(const std::vector<Token>& tokens, const std::vector<Csc>& set)
{
    // Initialize the output bit sequence with a reasonable capacity to avoid reallocations.
    Bits out;
    out.reserve(tokens.size() * 2);
    // Iterate over the tokens to reconstruct the original bit sequence.
    for (const Token& t : tokens)
    {
        if (t.csc < 0)
        {
            out.push_back(t.bit);
        }
        else
        {
            const Csc& c = set[t.csc];
            for (int k = c.len - 1; k >= 0; --k)
            {
                out.push_back((c.value >> k) & 1);
            }
        }
    }
    return out;
}

std::vector<Token> CorruptTokens(const std::vector<Token>& in, size_t setSize, double pLit, double pCsc, const std::function<double()>& uniform)
{
    std::vector<Token> out = in;
    // A CSC error selects a different code uniformly; with no alternative, use a literal zero.
    for (Token& t : out)
    {
        if (t.csc < 0)
        {
            if (pLit > 0 && uniform() < pLit)
            {
                t.bit ^= 1;
            }
        }
        else if (pCsc > 0 && uniform() < pCsc)
        {
            if (setSize > 1)
            {
                size_t k = static_cast<size_t>(uniform() * (setSize - 1));
                if (k >= setSize - 1)
                {
                    k = setSize - 2;
                }
                t.csc = static_cast<int16_t>(k >= static_cast<size_t>(t.csc) ? k + 1 : k);
            }
            else
            {
                t.csc = -1;
                t.bit = 0;
            }
        }
    }
    return out;
}

size_t PositionalBitErrors(const Bits& a, const Bits& b)
{
    const size_t m = std::min(a.size(), b.size());
    size_t err = 0;
    // Count the number of positional bit errors between the two bit sequences.
    for (size_t i = 0; i < m; ++i)
    {
        err += (a[i] != b[i]);
    }
    err += (a.size() > b.size()) ? (a.size() - b.size()) : (b.size() - a.size());
    return err;
}

} 
