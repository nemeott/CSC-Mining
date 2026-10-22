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


input_stream = "010001000000000000000000000000001001000000000000000000000000000001100001011101000110100000110110000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000010001000000000000000001000000000000000000000000000001000000000000010110011000011111111111111111010001000000000000000010000000000000000000000000000001000000000011110010001111000110010100000110010001000000000000000011000000000000000000000000000001000000000000100100000000000000000000000000010001000000000000000100000000000000000000000000000001000000000000010111000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000010001000000000000000110000000000000000000000000000001000000000011000011111111111111111111111111010001000000000000000111000000000000000000000000000001000000000010101100111111111111111111111111010001000000000000001000000000000000000000000000000001000000000000001100000000000000000000000000010001000000000000001001000000000000000000000000000001000000000000000000000000000000000000000000010001000000000000001010000000000000000000000000000001000000000010010010000000000000000000000000100000000000000000000000000000001111111111111111111111111111111111111111111111111011100010000111100101100101101001010101001001111011100010000111100101100101101001010101001001110001000010111101001010110001000100110000110010100000111000000000000000000000000001100100000000000000000100000000000000000001001101010011010010010100011101000011010011110100110101001101001011010100111101001110010011000101100100101101010101000111001001100001011000110110010101100100000000010000100010001100"

FRAME_SIZE = len(input_stream)  # bonus_ratio is relative to the whole frame, fixed

# All bit sequences from length 2 to 6 (124 total) (00, 01, 10, 11, 000, 001, 010 ..., 111111)
BIT_SEQUENCES = set()
for i in range(2, 7):
    for n in range(2**i):
        BIT_SEQUENCES.add(format(n, f"0{i}b"))

set1 = sorted(BIT_SEQUENCES, key=lambda p: (len(p), p))  # stable order


def mine_bit_patterns(input_stream, set1, frame_size, threshold=0.10, max_rounds=None):
    """Greedy multi-round bit pattern (CSC) mining from the LiFOD paper.

    Returns a list of (pattern, bonus_bits, bonus_ratio) for each accepted round.
    """
    set2 = [input_stream]  # bit segments, starts as the whole frame
    results = []
    round_num = 0

    while True:
        round_num += 1
        if max_rounds is not None and round_num > max_rounds:
            break

        bonus = {}  # pattern -> total bonus bits this round, across all segments

        m = 0
        M = len(set2)
        while m < M:
            S = set2[m]
            m += 1
            L = len(S)

            n = 0
            N = len(set1)
            while n < N:
                P = set1[n]
                n += 1
                k = len(P)

                i = 0
                while i <= L - k:
                    C = S[i : i + k]
                    if C == P:
                        bonus[P] = bonus.get(P, 0) + (k - 1)
                        i += k
                    else:
                        i += 1

        print(bonus.values())

        if not bonus:
            break  # no more matches anywhere; nothing left to mine

        # decide CSC-R: pattern with the maximum bonus this round
        csc_pattern = max(bonus, key=lambda p: bonus[p])
        csc_bonus = bonus[csc_pattern]
        bonus_ratio = csc_bonus / frame_size

        if bonus_ratio < threshold:
            # this round's pattern is rejected; stop, keep only prior rounds
            break

        results.append((csc_pattern, csc_bonus, bonus_ratio))

        # strip CSC-R from set2: split each segment around every match of csc_pattern,
        # keeping fragments separate rather than concatenating leftovers
        new_set2 = []
        for seg in set2:
            k = len(csc_pattern)
            i = 0
            start = 0
            while i <= len(seg) - k:
                if seg[i : i + k] == csc_pattern:
                    frag = seg[start:i]
                    if frag:
                        new_set2.append(frag)
                    i += k
                    start = i
                else:
                    i += 1
            frag = seg[start:]
            if frag:
                new_set2.append(frag)
        set2 = new_set2

        print(
            f"Round {round_num}: CSC-{round_num} = {csc_pattern!r}, "
            f"bonus={csc_bonus}, bonus_ratio={bonus_ratio:.3f}, "
            f"segments_left={len(set2)}",
        )

    return results


if __name__ == "__main__":
    results = mine_bit_patterns(input_stream, set1, FRAME_SIZE)
    print("\nFinal CSCs:")
    for idx, (pattern, bonus_bits, ratio) in enumerate(results, 1):
        print(
            f"  CSC-{idx}: pattern={pattern!r}, matches={bonus_bits // (len(pattern) - 1)}, bonus_bits={bonus_bits}, bonus_ratio={ratio:.3f}"
        )
