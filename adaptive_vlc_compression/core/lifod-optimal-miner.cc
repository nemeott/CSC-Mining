/**
 * @file lifod-optimal-miner.cc
 * @author Nathan Emeott
 * @author Wyatt Cliff
 * @brief Implementations for LiFOD compensation-symbol miners.
 */

#include "lifod-optimal-miner.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <vector>

#include "lifod-miner.h"
#include "lifod-types.h"

namespace lifod {
namespace {

// Flip to false to silence the per-phase report on stderr
constexpr bool kProfile = true;

constexpr uint8_t kMaxSupportedLen = 8; // Windows are one byte per position
constexpr size_t kValueStride = 256;    // Table index = length * 256 + value
constexpr size_t kTableSize = (kMaxSupportedLen + 1) * kValueStride;
constexpr size_t kCheckpointBits = size_t{1} << 20; // Spacing of greedy-count snapshots
constexpr size_t kHistorySize = 16;                 // Power of two, larger than the longest pattern (at most 8)
constexpr size_t kHistoryMask = kHistorySize - 1;

struct Lap {
    std::chrono::steady_clock::time_point time = std::chrono::steady_clock::now();
    double ms() {
        const auto now = std::chrono::steady_clock::now();
        const double difference = std::chrono::duration<double, std::milli>(now - time).count();
        time = now;
        return difference;
    }
};

struct Profile {
    double windows_ms = 0, collect_ms = 0, sort_ms = 0, pairs_ms = 0;
    size_t num_candidates = 0;
    size_t pairs_run = 0, pairs_aborted = 0;
    double aborted_scan_fraction_sum = 0; ///< For aborted pairs: fraction of the stream scanned
    size_t outer_visited = 0, inner_visited = 0, inner_pruned_by_bound = 0;
};

struct Candidate {
    uint8_t pattern_length;
    uint32_t pattern_value;
    uint64_t solo_bonus;         ///< Greedy match count * (length - 1)
    uint32_t num_greedy_matches; ///< Greedy non-overlapping match count over the whole stream
};

/// Whether or not the pattern's solo bonus meets the minimum ratio requirement for inclusion in the candidate set.
bool meets_ratio(const uint64_t bonus, const size_t num_bits, const double min_ratio) {
    return bonus > 0 && static_cast<double>(bonus) / num_bits >= min_ratio;
}

/// Smallest bonus that `meets_ratio()` accepts (robust to floating-point rounding).
uint64_t min_bonus_for_ratio(const size_t num_bits, const double min_ratio) {
    // Smallest number so that bonus / num_bits >= min_ratio, rounded up to the next integer.
    uint64_t min = min_ratio > 0 ? static_cast<uint64_t>(std::ceil(min_ratio * static_cast<double>(num_bits))) : 1;
    min = std::max<uint64_t>(min, 1);

    // Adjust min to the smallest value that meets the ratio, in case of rounding errors.
    while (!meets_ratio(min, num_bits, min_ratio)) {
        ++min;
    }
    while (min > 1 && meets_ratio(min - 1, num_bits, min_ratio)) {
        --min;
    }

    return min;
}

/// Descending solo bonus for pair-search pruning; ties broken by length, then value.
bool candidate_comes_first(const Candidate& left, const Candidate& right) {
    if (left.solo_bonus != right.solo_bonus) {
        return left.solo_bonus > right.solo_bonus;
    }
    if (left.pattern_length != right.pattern_length) {
        return left.pattern_length < right.pattern_length;
    }
    return left.pattern_value < right.pattern_value;
}

/// window[p] = bits p..p+M-1 packed MSB-first, zero-padded past the end
/// The value of a length-l pattern at p is window[p] >> (M - l).
/// Costs n bytes and one bit read per position.
std::vector<uint8_t> build_windows(const Bits& bits, const uint8_t max_length) {
    const size_t num_bits = bits.size();
    std::vector<uint8_t> window(num_bits);

    uint8_t next = 0; // window[p + 1]
    for (size_t bit_idx = num_bits; bit_idx-- > 0;) {
        // TODO: Does this need get_bit_pattern_value?
        const auto bit = static_cast<uint8_t>(get_bit_pattern_value(bits, bit_idx, 1) & 1U);
        next = static_cast<uint8_t>((bit << (max_length - 1)) | (next >> 1));
        window[bit_idx] = next;
    }

    return window;
}

struct Scan {
    std::vector<Candidate> candidates;
    /// Greedy match counts of every (length, value), snapshotted before scan position k * kCheckpointBits.
    /// Used for exact upper bounds in the pair DP.
    std::vector<uint32_t> snapshots;
    size_t num_snapshots = 0;
};

/// One pass over the stream updates all pattern lengths together.
/// Only keeps candidates whose solo bonus passes the ratio: can be the first CSC or the second.
Scan collect_candidates(const std::vector<uint8_t>& window, const uint8_t max_length, const double min_ratio) {
    const size_t window_size = window.size();
    Scan scan;
    std::vector<uint32_t> next_free(kTableSize, 0);
    std::vector<uint32_t> greedy(kTableSize, 0);

    const auto visit = [&](const size_t window_idx, const uint8_t max_length_here) {
        const unsigned bit = window[window_idx];
        for (uint8_t len = kMinPatternLen; len <= max_length_here; ++len) {
            const size_t idx = (len * kValueStride) + (bit >> (max_length - len));
            if (window_idx >= next_free[idx]) {
                ++greedy[idx];
                next_free[idx] = static_cast<uint32_t>(window_idx + len);
            }
        }
    };

    // Visit every position in the window, but only consider patterns that fit.
    size_t window_idx = 0;
    if (window_size >= max_length) {
        const size_t last_full = window_size - max_length; // Every length fits for window_idx <= last_full
        for (size_t base = 0; base <= last_full; base += kCheckpointBits) {
            scan.snapshots.insert(scan.snapshots.end(), greedy.begin(), greedy.end());
            ++scan.num_snapshots;
            const size_t end = std::min(base + kCheckpointBits - 1, last_full);
            for (window_idx = base; window_idx <= end; ++window_idx) {
                visit(window_idx, max_length);
            }
        }
        window_idx = last_full + 1;
    }
    // Handle the tail of the window, where some lengths do not fit.
    for (; window_idx + kMinPatternLen <= window_size; ++window_idx) {
        visit(window_idx, static_cast<uint8_t>(std::min<size_t>(max_length, window_size - window_idx)));
    }

    // Convert greedy match counts to solo bonuses and filter by ratio.
    for (uint8_t pattern_length = kMinPatternLen; pattern_length <= max_length; ++pattern_length) {
        for (uint32_t pattern_value = 0; pattern_value < (1U << pattern_length); ++pattern_value) {
            const uint32_t num_greedy_matches = greedy[(pattern_length * kValueStride) + pattern_value];
            const uint64_t solo_bonus = uint64_t{num_greedy_matches} * (pattern_length - 1);
            if (meets_ratio(solo_bonus, window_size, min_ratio))
                scan.candidates.push_back({pattern_length, pattern_value, solo_bonus, num_greedy_matches});
        }
    }

    return scan;
}

struct PairContext {
    const std::vector<uint8_t> window;
    size_t num_bits;
    uint8_t max_pattern_length;
    const std::vector<uint32_t>* snapshots;
    size_t num_snapshots;
};

/// Exact best bonus using both patterns with non-overlapping matches, computed from the windows.
/// Returns false if the pair provably cannot reach `target`; `scan_fraction_at_abort` is then set.
bool compute_pair_bonus(const PairContext& context, const Candidate& first, const Candidate& second,
                        const uint64_t target, uint64_t& result, double& scan_fraction_at_abort) {
    const std::vector<uint8_t>& window = context.window;
    const size_t num_bits = context.num_bits;
    const size_t max_length = context.max_pattern_length;

    // Per-pattern constants.
    const size_t first_length = first.pattern_length;
    const size_t second_length = second.pattern_length;
    const auto first_shift = static_cast<unsigned>(max_length - first_length);
    const auto second_shift = static_cast<unsigned>(max_length - second_length);
    const unsigned first_value = first.pattern_value;
    const unsigned second_value = second.pattern_value;
    const uint64_t first_bonus = first_length - 1; // Bits saved per match
    const uint64_t second_bonus = second_length - 1;
    const size_t first_table_index = (first_length * kValueStride) + first_value;
    const size_t second_table_index = (second_length * kValueStride) + second_value;

    // best_ending_by[p & mask] = best bonus using only matches that end at or before bit p.
    // A match ending at `end` starts less than kHistorySize bits back, so only recent entries are read.
    std::array<uint64_t, kHistorySize> best_ending_by{};
    uint64_t best = 0;
    size_t end = 1; // The DP decides the best bonus for matches ending at or before this bit.

    // Head: a match may not fit yet, so check that it starts at or after bit 0.
    for (; end < max_length && end <= num_bits; ++end) {
        uint64_t candidate = best;
        if (end >= first_length && (window[end - first_length] >> first_shift) == first_value) {
            candidate = std::max(candidate, best_ending_by[(end - first_length) & kHistoryMask] + first_bonus);
        }
        if (end >= second_length && (window[end - second_length] >> second_shift) == second_value) {
            candidate = std::max(candidate, best_ending_by[(end - second_length) & kHistoryMask] + second_bonus);
        }
        best = candidate;
        best_ending_by[end & kHistoryMask] = best;
    }

    // Tail: every match fits. Every kCheckpointBits positions, compare an upper bound on the final
    // bonus with the target and give up if it can't be reached.
    //
    // Snapshot k holds the greedy match counts before position k * kCheckpointBits. Those matches all
    // end before checkpoint k, so each pattern can earn at most (total - snapshot) * bonus after it.
    size_t checkpoint_index = 0;
    size_t next_checkpoint = 2 * max_length;
    while (end <= num_bits) {
        const size_t segment_end = std::min(next_checkpoint, num_bits);
        for (; end <= segment_end; ++end) {
            uint64_t candidate = best;
            if ((window[end - first_length] >> first_shift) == first_value) {
                candidate = std::max(candidate, best_ending_by[(end - first_length) & kHistoryMask] + first_bonus);
            }
            if ((window[end - second_length] >> second_shift) == second_value) {
                candidate = std::max(candidate, best_ending_by[(end - second_length) & kHistoryMask] + second_bonus);
            }
            best = candidate;
            best_ending_by[end & kHistoryMask] = best;
        }

        if (segment_end == next_checkpoint && checkpoint_index < context.num_snapshots) {
            const uint32_t* snapshot = context.snapshots->data() + (checkpoint_index * kTableSize);
            const uint64_t upper_bound =
                best + (uint64_t{first.num_greedy_matches - snapshot[first_table_index]} * first_bonus) +
                (uint64_t{second.num_greedy_matches - snapshot[second_table_index]} * second_bonus);
            if (upper_bound < target) {
                scan_fraction_at_abort = static_cast<double>(segment_end) / static_cast<double>(num_bits);
                return false;
            }
        }
        ++checkpoint_index;
        next_checkpoint += kCheckpointBits;
    }

    result = best;
    return true;
}

struct BestChoice {
    uint64_t bonus;
    size_t first;
    size_t second;
};

/// Ratio rules are enforced here, so the new candidate is always a valid result.
/// The first CSC clears the ratio, the second by its marginal gain over it.
void search_pairs(const std::vector<Candidate>& candidates, const PairContext& context, const double min_ratio,
                  BestChoice& best, Profile& profile) {
    const uint64_t min_marginal = min_bonus_for_ratio(context.num_bits, min_ratio);
    for (size_t i = 0; i + 1 < candidates.size(); ++i) {
        const Candidate& a = candidates[i];
        if (2 * a.solo_bonus <= best.bonus) {
            break; // every partner has solo_bonus <= a.solo_bonus
        }
        ++profile.outer_visited;
        for (size_t j = i + 1; j < candidates.size(); ++j) {
            const Candidate& b = candidates[j];
            ++profile.inner_visited;
            if (a.solo_bonus + b.solo_bonus <= best.bonus) {
                ++profile.inner_pruned_by_bound;
                break;
            }
            // A pair wins only if it beats the current best and its gain clears the ratio
            const uint64_t target = std::max(best.bonus + 1, a.solo_bonus + min_marginal);
            uint64_t pair = 0;
            double scan_fraction = 1.0;
            ++profile.pairs_run;
            if (!compute_pair_bonus(context, a, b, target, pair, scan_fraction)) {
                ++profile.pairs_aborted;
                profile.aborted_scan_fraction_sum += scan_fraction;
                continue;
            }
            if (pair >= target) {
                best = {pair, i, j};
            }
        }
    }
}

void print_profile(const Profile& profile, const size_t num_bits, const size_t working_set_bytes) {
    std::fprintf(stderr, "[optimal-miner] n=%zu bits, candidates=%zu\n", num_bits, profile.num_candidates);
    std::fprintf(stderr, "  windows %9.1f ms\n  collect %9.1f ms\n  sort    %9.1f ms\n  pairs   %9.1f ms\n",
                 profile.windows_ms, profile.collect_ms, profile.sort_ms, profile.pairs_ms);
    std::fprintf(stderr, "  outer visited=%zu, inner visited=%zu (bound-pruned breaks=%zu)\n", profile.outer_visited,
                 profile.inner_visited, profile.inner_pruned_by_bound);
    std::fprintf(stderr, "  pair DPs started=%zu, aborted early=%zu", profile.pairs_run, profile.pairs_aborted);
    if (profile.pairs_aborted > 0) {
        std::fprintf(stderr, " (avg %.1f%% of stream scanned before abort)",
                     100.0 * profile.aborted_scan_fraction_sum / static_cast<double>(profile.pairs_aborted));
    }
    std::fprintf(stderr, "\n  working set %.1f MB\n", static_cast<double>(working_set_bytes) / (1024.0 * 1024.0));
}

} // namespace

MineResult OptimalMiner::Mine(const Bits& bits, const MinerParams& params) {
    const auto start_time = std::chrono::steady_clock::now();
    MineResult results;
    Profile profile;

    const uint8_t max_length = AdaptiveSymbolWidth(params.snrDb, params.thresholds, params.device, params.maxLen, bits.size());
    results.maxLenUsed = max_length;
    const size_t max_num_cscs = std::min(params.maxCscs, kHardMaxCscs);
    const size_t num_bits = bits.size();
    size_t working_set_bytes = 0;

    if (max_num_cscs > 0 && num_bits >= kMinPatternLen) {
        if (max_length > kMaxSupportedLen) {
            throw std::runtime_error("OptimalMiner: maxLen above 8 is not supported (yet?)");
        }
        Lap lap;
        const std::vector<uint8_t> window = build_windows(bits, max_length);
        profile.windows_ms = lap.ms();

        Scan scan = collect_candidates(window, max_length, params.minBonusRatio);
        profile.collect_ms = lap.ms();
        std::vector<Candidate>& candidates = scan.candidates;
        profile.num_candidates = candidates.size();

        if (!candidates.empty()) {
            std::sort(candidates.begin(), candidates.end(), candidate_comes_first);
            profile.sort_ms = lap.ms();

            BestChoice best = {candidates[0].solo_bonus, 0, SIZE_MAX};
            if (max_num_cscs >= 2 && candidates.size() > 1) {
                const PairContext context{window, num_bits, max_length, &scan.snapshots, scan.num_snapshots};
                search_pairs(candidates, context, params.minBonusRatio, best, profile);
            }
            profile.pairs_ms = lap.ms();

            for (size_t idx : {best.first, best.second}) {
                if (idx == SIZE_MAX) {
                    continue;
                }
                results.set.push_back(
                    {candidates[idx].pattern_length, static_cast<uint8_t>(candidates[idx].pattern_value)});
                ++results.rounds;
            }
        }
        working_set_bytes =
            window.size() + (candidates.size() * sizeof(Candidate)) + (scan.snapshots.size() * sizeof(uint32_t));
    }

    results.workingSetBytes = working_set_bytes;
    results.miningSeconds = elapsed_seconds(start_time);
    if (kProfile) {
        print_profile(profile, num_bits, working_set_bytes);
    }
    return results;
}

} // namespace lifod
