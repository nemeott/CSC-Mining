# Input: A bit stream of a PHY frame Frame
# Output: Multiple bit pattern: CSC-I, CSC-II, ...
# R <- 1; // round number
# set1 <- bit sequences ;
# set2 <- bit segments;
# N <- size (set1);
# M <- size (set2);
# n <- 0; // index of set1
# m <- 0; // index of set2
# S // bit segment
# C // check area in S
# P // bit sequences in set1
# while bonus_ratio > 10% do
#     bonus <- 0;
#     R++;
#     S, C, P <- empty string;
#     while m < M do
#         S <- set2[m++];
#         L <- size(S);
#         while n < N do
#             P <- set1[n++];
#             k <- size(P) ;
#             i <- 0;
#             while i < L - k do
#                 C <- bits from S[i] to S[i+k];
#                 if C == P then
#                     bonus[n]+ (k-1);
#                     i <- i + k;
#                 else
#                     i <- i + 1;
#     decide CSC-R;
#     strip CSC-R from set2;


# Input: A bit stream of a PHY frame Frame
# Output: Multiple bit pattern: CSC-I, CSC-II, ...

input_stream = "1001010101110001"
# input_stream = "10001010101000101010000010101000101000101010101010101001010010010010"

# All bit sequences from length 2 to 6 (124 total) (00, 01, 10, 11, 000, 001, 010 ..., 111111)
BIT_SEQUENCES = set()
for i in range(2, 7):
    for n in range(2**i):
        BIT_SEQUENCES.add(format(n, f"0{i}b"))

BIT_SEQUENCES = sorted(BIT_SEQUENCES, key=lambda p: (len(p), p))  # Stable order
NUM_PATTERNS = len(BIT_SEQUENCES)


def mine_bit_patterns(input_stream, threshold=0.10, max_rounds=None):
    """Greedy multi-round bit pattern (CSC) mining from the LiFOD paper.

    Returns a list of (pattern, bonus_bits, bonus_ratio) for each accepted round.
    """
    bit_segments = [input_stream]  # Bit segments, starts as the whole frame
    results = []
    round_num = 0

    while True:
        round_num += 1
        if max_rounds is not None and round_num > max_rounds:
            break

        bonus = {}  # (Pattern: total bonus bits this round across all segments)

        segment_idx = 0
        num_segments = len(bit_segments)
        while segment_idx < num_segments:  # Loop over each segment
            segment = bit_segments[segment_idx]
            segment_idx += 1
            segment_len = len(segment)

            pattern_idx = 0
            while pattern_idx < NUM_PATTERNS:  # Loop over each bit pattern
                pattern = BIT_SEQUENCES[pattern_idx]
                pattern_idx += 1
                pattern_len = len(pattern)

                i = 0
                # * Fixed from the original pseudo-code (was <, not <=)
                while i <= segment_len - pattern_len:  # Loop over each possible match
                    # Count bonus bits if this match is found
                    check_area = segment[i : i + pattern_len]
                    if check_area == pattern:
                        bonus[pattern] = bonus.get(pattern, 0) + (pattern_len - 1)
                        i += pattern_len
                    else:
                        i += 1

        # No more matches
        if not bonus:
            break

        # Decide CSC-R: pattern with the maximum bonus this round
        csc_pattern = max(bonus, key=lambda p: bonus[p])
        csc_bonus = bonus[csc_pattern]
        bonus_ratio = csc_bonus / len(input_stream)

        # Stop if bonus ratio below the threshold
        if bonus_ratio < threshold:
            break

        results.append((csc_pattern, csc_bonus, bonus_ratio))

        # Strip CSC-R from bit_segments: split each segment around every csc_pattern match
        new_segments = []
        for segment in bit_segments:  # Loop through each bit segment
            pattern_len = len(csc_pattern)
            i = 0
            start = 0
            while i <= len(segment) - pattern_len:  # Loop through each pattern match in the segment
                if segment[i : i + pattern_len] == csc_pattern:
                    fragment = segment[start:i]
                    if fragment:
                        new_segments.append(fragment)
                    i += pattern_len
                    start = i
                else:
                    i += 1
            fragment = segment[start:]
            if fragment:
                new_segments.append(fragment)
        bit_segments = new_segments  # Update bit_segments with the stripped segments

        print(
            f"Round {round_num}: CSC-{round_num} = {csc_pattern!r}, "
            f"bonus={csc_bonus}, bonus_ratio={bonus_ratio:.3f}, "
            f"segments_left={len(bit_segments)}",
        )

    return results


if __name__ == "__main__":
    results = mine_bit_patterns(input_stream)
    print("\nFinal CSCs:")
    for idx, (pattern, bonus_bits, ratio) in enumerate(results, 1):
        print(
            f"  CSC-{idx}: pattern={pattern!r}, matches={bonus_bits // (len(pattern) - 1)}, "
            f"bonus_bits={bonus_bits}, bonus_ratio={ratio:.3f}"
        )
