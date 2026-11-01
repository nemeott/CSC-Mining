#!/usr/bin/env python3
"""Sweep methods x distances x seeds.

Always runs the standalone bench (fast, no ns-3). With --ns3 it also runs the ns-3 example
for every point (slower, but exercises the simulator path and simulated-time throughput).
Outputs: <out>/bench_sweep.csv and, with --ns3, <out>/ns3_sweep.csv
"""
import argparse
import csv
import io
import os
import statistics
import subprocess
import sys

BENCH = "build/core/lifod_bench"
NS3 = os.environ.get("NS3_DIR", "/opt/ns3")


def run(cmd, **kw):
    r = subprocess.run(cmd, capture_output=True, text=True, **kw)
    if r.returncode != 0:
        sys.exit(f"command failed: {' '.join(cmd)}\n{r.stderr}")
    return r.stdout


def format_table(headers, rows):
    widths = [
        max([len(str(header))] + [len(str(row[index])) for row in rows])
        for index, header in enumerate(headers)
    ]
    separator = "-+-".join("-" * width for width in widths)
    lines = [
        " | ".join(str(value).ljust(widths[index]) for index, value in enumerate(headers)),
        separator,
    ]
    lines.extend(
        " | ".join(str(value).ljust(widths[index]) for index, value in enumerate(row))
        for row in rows
    )
    return "\n".join(lines)


def compare_sweep_results(core_header, core_rows, ns3_header, ns3_rows):
    core_records = [dict(zip(core_header, row)) for row in core_rows]
    ns3_records = [dict(zip(ns3_header, row)) for row in ns3_rows]
    ns3_by_key = {
        (record["seed"], record["method"], record["distance_m"]): record
        for record in ns3_records
    }
    checks = []
    mismatches = []

    for core in core_records:
        key = (core["seed"], core["method"], core["distance_m"])
        ns3 = ns3_by_key.get(key)
        if ns3 is None:
            mismatches.append(f"missing ns-3 result for seed/method/distance {key}")
            checks.append([*key, "MISSING", "MISSING", "MISSING", "MISSING", "FAIL"])
            continue

        exact_fields = ("orig_bits", "wire_symbols", "avg_symbol_width", "avg_codebook_entries")
        mismatched_fields = [field for field in exact_fields if core[field] != ns3[field]]
        if abs(float(core["snr_db"]) - float(ns3["snr_db"])) > 0.01:
            mismatched_fields.append("snr_db")
        status = "PASS" if not mismatched_fields else "FAIL"
        if mismatched_fields:
            mismatches.append(
                f"{key}: mismatched {', '.join(mismatched_fields)} "
                f"(core wire symbols={core['wire_symbols']}, ns-3 wire symbols={ns3['wire_symbols']})"
            )
        checks.append(
            [
                *key,
                f"{float(core['snr_db']):.2f}",
                core["wire_symbols"],
                ns3["wire_symbols"],
                status,
            ]
        )

    return checks, mismatches


def compare_methods_by_distance(records, distances, include_rates=False):
    grouped = {}
    for record in records:
        grouped.setdefault((record["method"], record["distance_m"]), {})[record["seed"]] = record

    rows = []
    for distance in distances.split(","):
        greedy_by_seed = grouped.get(("greedy", distance), {})
        proposed_by_seed = grouped.get(("proposed", distance), {})
        seeds = sorted(set(greedy_by_seed) & set(proposed_by_seed), key=int)
        if not seeds:
            continue

        greedy = [greedy_by_seed[seed] for seed in seeds]
        proposed = [proposed_by_seed[seed] for seed in seeds]

        def mean(records_for_method, field):
            return statistics.mean(float(record[field]) for record in records_for_method)

        def percent_change(candidate, baseline):
            return "n/a" if baseline == 0 else f"{(candidate / baseline - 1) * 100:+.2f}%"

        snr = mean(greedy, "snr_db")
        greedy_ber = mean(greedy, "ber")
        proposed_ber = mean(proposed, "ber")
        if include_rates:
            greedy_throughput = mean(greedy, "throughput_bps")
            proposed_throughput = mean(proposed, "throughput_bps")
            greedy_goodput = mean(greedy, "goodput_bps")
            proposed_goodput = mean(proposed, "goodput_bps")
            rows.append(
                [
                    f"{float(distance):g}",
                    f"{snr:.2f}",
                    f"{greedy_throughput / 1000:.2f}",
                    f"{proposed_throughput / 1000:.2f}",
                    percent_change(proposed_throughput, greedy_throughput),
                    f"{greedy_goodput / 1000:.2f}",
                    f"{proposed_goodput / 1000:.2f}",
                    percent_change(proposed_goodput, greedy_goodput),
                    f"{greedy_ber:.6f}",
                    f"{proposed_ber:.6f}",
                ]
            )
        else:
            greedy_symbols = mean(greedy, "wire_symbols")
            proposed_symbols = mean(proposed, "wire_symbols")
            rows.append(
                [
                    f"{float(distance):g}",
                    f"{snr:.2f}",
                    f"{greedy_symbols:,.0f}",
                    f"{proposed_symbols:,.0f}",
                    percent_change(proposed_symbols, greedy_symbols),
                    f"{greedy_ber:.6f}",
                    f"{proposed_ber:.6f}",
                    f"{proposed_ber - greedy_ber:+.6f}",
                ]
            )
    return rows


def encoding_parameters_by_distance(records, distances):
    grouped = {}
    for record in records:
        grouped.setdefault((record["method"], record["distance_m"]), []).append(record)

    rows = []
    for distance in distances.split(","):
        greedy = grouped.get(("greedy", distance), [])
        proposed = grouped.get(("proposed", distance), [])
        if not greedy or not proposed:
            continue

        def mean(records_for_method, field):
            return statistics.mean(float(record[field]) for record in records_for_method)

        rows.append(
            [
                f"{float(distance):g}",
                f"{mean(greedy, 'snr_db'):.2f}",
                f"{mean(greedy, 'windows'):.0f}",
                f"{mean(greedy, 'orig_bits') / mean(greedy, 'windows'):,.0f}",
                f"{mean(greedy, 'avg_symbol_width'):.1f}",
                f"{mean(greedy, 'avg_codebook_entries'):.1f}",
                f"{mean(proposed, 'avg_symbol_width'):.1f}",
                f"{mean(proposed, 'avg_codebook_entries'):.1f}",
            ]
        )
    return rows


def write_sweep_report(
    path,
    data_dir,
    methods,
    distances,
    seeds,
    train,
    header,
    rows,
    ns3_header=None,
    ns3_rows=None,
    comparison_rows=None,
    mismatches=None,
):
    records = [dict(zip(header, row)) for row in rows]
    grouped = {}
    for record in records:
        grouped.setdefault((record["method"], record["distance_m"]), []).append(record)

    summary_rows = []
    for method in methods.split(","):
        for distance in distances.split(","):
            selected = grouped.get((method, distance), [])
            if not selected:
                continue

            def values(column):
                return [float(record[column]) for record in selected]

            def mean_and_sd(column, digits=3):
                samples = values(column)
                return f"{statistics.mean(samples):.{digits}f} ± {statistics.pstdev(samples):.{digits}f}"

            summary_rows.append(
                [
                    method,
                    f"{float(distance):g}",
                    mean_and_sd("snr_db", 2),
                    f"{statistics.mean(values('orig_bits')):,.0f}",
                    f"{statistics.mean(values('wire_symbols')):,.0f}",
                    mean_and_sd("throughput_gain", 2),
                    mean_and_sd("ber", 6),
                    mean_and_sd("mining_ms_mean"),
                ]
            )

    run_rows = [
        [
            record["seed"],
            record["method"],
            f"{float(record['distance_m']):g}",
            f"{float(record['snr_db']):.2f}",
            f"{int(record['orig_bits']):,}",
            f"{int(record['wire_symbols']):,}",
            f"{float(record['throughput_gain']) * 100:+.2f}%",
            f"{float(record['ber']):.6f}",
            f"{float(record['mining_ms_mean']):.3f}",
        ]
        for record in records
    ]
    core_compare_rows = compare_methods_by_distance(records, distances)
    encoding_parameter_rows = encoding_parameters_by_distance(records, distances)

    lines = [
        "GREEDY VS PROPOSED SNR SWEEP",
        "=" * 80,
        f"Data directory: {os.path.abspath(data_dir)}",
        f"Methods: {methods}",
        f"Distances (m): {distances}",
        f"Seeds: {seeds}",
        f"Training: {train}",
        "",
        "SUMMARY BY METHOD AND DISTANCE (mean ± population standard deviation)",
        format_table(
            [
                "Method",
                "Distance m",
                "SNR dB",
                "Data bits/run",
                "Wire symbols/run",
                "Bits/symbol gain",
                "BER",
                "Mining ms/window",
            ],
            summary_rows,
        ),
        "",
        "PER-RUN RESULTS",
        format_table(
            [
                "Seed",
                "Method",
                "Distance m",
                "SNR dB",
                "Data bits",
                "Wire symbols",
                "Bits/symbol gain",
                "BER",
                "Mining ms/window",
            ],
            run_rows,
        ),
            "",
            "SNR AND ENCODING PARAMETERS (core; same settings used by ns-3)",
            format_table(
                [
                    "Distance m",
                    "SNR dB",
                    "Windows/run",
                    "Avg window bits",
                    "Greedy max CSC len (bits)",
                    "Greedy CSC entries",
                    "Proposed Huffman width (bits)",
                    "Proposed codebook entries",
                ],
                encoding_parameter_rows,
            ),
        "",
        "SNR is computed from the configured link distance and channel parameters.",
        "Bits/symbol gain is (original bits / wire symbols) - 1; it is not simulated throughput.",
            "Greedy CSC length is its configured maximum; proposed uses Huffman symbols, not CSCs.",
        "The standalone sweep reports compression and BER, not simulated link airtime.",
        "",
        "GREEDY VS PROPOSED (CORE; paired seeds)",
        format_table(
            [
                "Distance m",
                "SNR dB",
                "Greedy symbols",
                "Proposed symbols",
                "Symbol change",
                "Greedy BER",
                "Proposed BER",
                "BER delta",
            ],
            core_compare_rows,
        ),
    ]

    if ns3_header and ns3_rows:
        ns3_records = [dict(zip(ns3_header, row)) for row in ns3_rows]
        ns3_grouped = {}
        for record in ns3_records:
            ns3_grouped.setdefault((record["method"], record["distance_m"]), []).append(record)

        ns3_summary_rows = []
        for method in methods.split(","):
            for distance in distances.split(","):
                selected = ns3_grouped.get((method, distance), [])
                if not selected:
                    continue

                def ns3_values(column):
                    return [float(record[column]) for record in selected]

                def ns3_mean_and_sd(column, digits=3):
                    samples = ns3_values(column)
                    return f"{statistics.mean(samples):.{digits}f} ± {statistics.pstdev(samples):.{digits}f}"

                ns3_summary_rows.append(
                    [
                        method,
                        f"{float(distance):g}",
                        ns3_mean_and_sd("snr_db", 2),
                        f"{statistics.mean(ns3_values('throughput_bps')) / 1000:.2f}",
                        f"{statistics.mean(ns3_values('goodput_bps')) / 1000:.2f}",
                        ns3_mean_and_sd("ber", 6),
                        ns3_mean_and_sd("mining_ms_mean"),
                    ]
                )

        ns3_run_rows = [
            [
                record["seed"],
                record["method"],
                f"{float(record['distance_m']):g}",
                f"{float(record['snr_db']):.2f}",
                f"{float(record['throughput_bps']) / 1000:.2f}",
                f"{float(record['goodput_bps']) / 1000:.2f}",
                f"{float(record['ber']):.6f}",
                f"{float(record['mining_ms_mean']):.3f}",
            ]
            for record in ns3_records
        ]
        ns3_compare_rows = compare_methods_by_distance(ns3_records, distances, include_rates=True)
        lines.extend(
            [
                "",
                "NS-3 RESULTS (mean ± population standard deviation across seeds)",
                format_table(
                    [
                        "Method",
                        "Distance m",
                        "SNR dB",
                        "Throughput kb/s",
                        "Goodput kb/s",
                        "BER",
                        "Mining ms/window",
                    ],
                    ns3_summary_rows,
                ),
                "",
                "NS-3 PER-RUN RESULTS",
                format_table(
                    [
                        "Seed",
                        "Method",
                        "Distance m",
                        "SNR dB",
                        "Throughput kb/s",
                        "Goodput kb/s",
                        "BER",
                        "Mining ms/window",
                    ],
                    ns3_run_rows,
                ),
                "",
                "NS-3 throughput and goodput are simulated rates, including modeled airtime.",
                "",
                "GREEDY VS PROPOSED (NS-3; paired seeds)",
                format_table(
                    [
                        "Distance m",
                        "SNR dB",
                        "Greedy throughput kb/s",
                        "Proposed throughput kb/s",
                        "Throughput change",
                        "Greedy goodput kb/s",
                        "Proposed goodput kb/s",
                        "Goodput change",
                        "Greedy BER",
                        "Proposed BER",
                    ],
                    ns3_compare_rows,
                ),
            ]
        )
        lines.extend(
            [
                "",
                "CORE / NS-3 DETERMINISTIC CONSISTENCY CHECK",
                "Checks data bits, wire symbols, selected width, codebook size, and SNR.",
                "BER is not required to match because the backends use different RNGs.",
                format_table(
                    ["Seed", "Method", "Distance m", "SNR dB", "Core symbols", "NS-3 symbols", "Status"],
                    comparison_rows or [],
                ),
                "CONSISTENCY RESULT: " + ("FAIL" if mismatches else "PASS"),
            ]
        )
        if mismatches:
            lines.extend(f"- {mismatch}" for mismatch in mismatches)
    lines.append("")
    output = os.path.abspath(path)
    os.makedirs(os.path.dirname(output) or ".", exist_ok=True)
    report_text = "\n".join(lines)
    with open(output, "w", encoding="utf-8") as report:
        report.write(report_text)
    return output, report_text


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--data", default="data/synth")
    ap.add_argument("--out", default="results")
    ap.add_argument("--methods", default="ook,greedy,proposed")
    ap.add_argument("--distances", default="1,2,3,4,5,6")
    ap.add_argument("--seeds", type=int, default=5)
    ap.add_argument("--train", default="prev", choices=["prev", "same"])
    ap.add_argument("--ns3", action="store_true")
    ap.add_argument("--text-out", default=None, help="human-readable report path")
    ap.add_argument("--extra", default="", help="extra args passed to lifod_bench")
    ap.add_argument("--snr-high", type=float, default=25.0)
    ap.add_argument("--snr-mid", type=float, default=15.0)
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)

    rows, header = [], None
    for seed in range(1, a.seeds + 1):
        out = run(
            [
                BENCH,
                "--data",
                a.data,
                "--methods",
                a.methods,
                "--distances",
                a.distances,
                "--train",
                a.train,
                "--seed",
                str(seed),
                "--snr-high",
                str(a.snr_high),
                "--snr-mid",
                str(a.snr_mid),
            ]
            + a.extra.split()
        )
        rd = list(csv.reader(io.StringIO(out)))
        header = rd[0]
        rows += rd[1:]
    with open(os.path.join(a.out, "bench_sweep.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(header)
        w.writerows(rows)
    print(f"wrote {len(rows)} rows to {a.out}/bench_sweep.csv")

    ns3_header = None
    ns3_rows = []
    comparison_rows = []
    mismatches = []
    if a.ns3:
        data_abs = os.path.abspath(a.data)
        first = True
        for m in a.methods.split(","):
            for d in a.distances.split(","):
                for seed in range(1, a.seeds + 1):
                    args = (f"lifod-compare --data={data_abs} --method={m} --distance={d} "
                            f"--seed={seed} --format=csv "
                            f"--snrHighDb={a.snr_high} --snrMidDb={a.snr_mid} "
                            f"--trainOnPrev={'true' if a.train == 'prev' else 'false'} "
                            f"--skipFirstWindow={'true' if a.train == 'prev' else 'false'}")
                    if first:
                        args += " --header=true"
                    out = run([f"{NS3}/ns3", "run", args], cwd=NS3)
                    parsed = list(csv.reader(io.StringIO(out)))
                    csv_header = next((row for row in parsed if row and row[0] == "method"), None)
                    result_row = next(
                        (row for row in parsed if row and row[0] == m and len(row) == 15), None
                    )
                    if csv_header:
                        ns3_header = ["seed"] + csv_header
                    if result_row is None or ns3_header is None:
                        raise RuntimeError(
                            f"Could not parse ns-3 CSV result for {m}, distance {d}, seed {seed}:\n{out}"
                        )
                    ns3_rows.append([str(seed)] + result_row)
                    first = False

        ns3_path = os.path.join(a.out, "ns3_sweep.csv")
        with open(ns3_path, "w", newline="", encoding="utf-8") as result_file:
            writer = csv.writer(result_file)
            writer.writerow(ns3_header)
            writer.writerows(ns3_rows)
        print(f"wrote {len(ns3_rows)} rows to {ns3_path}")
        comparison_rows, mismatches = compare_sweep_results(
            header, rows, ns3_header, ns3_rows
        )

    report_path = a.text_out or os.path.join(a.out, "sweep_report.txt")
    report_path, report = write_sweep_report(
        report_path,
        a.data,
        a.methods,
        a.distances,
        a.seeds,
        a.train,
        header,
        rows,
        ns3_header,
        ns3_rows,
        comparison_rows,
        mismatches,
    )
    print(f"\nWrote readable sweep report to {report_path}\n")
    print(report)
    if mismatches:
        sys.exit("Core/ns-3 sweep consistency check failed; see report for details.")


if __name__ == "__main__":
    main()
