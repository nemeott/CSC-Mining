#!/usr/bin/env python3
"""Compare greedy CSC and proposed Huffman with the standalone core (no ns-3)."""
import argparse
import csv
import io
import os
import statistics
import subprocess
import sys


METHODS = ("greedy", "proposed")
BENCH = os.path.abspath("build/core/lifod_bench")


def format_table(headers, rows):
    widths = [
        max(len(str(header)), *(len(str(row[index])) for row in rows))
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


def run_one(method, seed, data_dir, distance, train):
    command = [
        BENCH,
        "--data",
        data_dir,
        "--methods",
        method,
        "--distances",
        str(distance),
        "--train",
        train,
        "--seed",
        str(seed),
    ]
    result = subprocess.run(command, capture_output=True, text=True)
    if result.returncode:
        raise RuntimeError(
            f"Standalone benchmark failed for {method}, seed {seed}:\n"
            f"{result.stdout}{result.stderr}"
        )
    parsed = list(csv.DictReader(io.StringIO(result.stdout)))
    if len(parsed) != 1:
        raise RuntimeError(
            f"Expected one benchmark result for {method}, seed {seed}; "
            f"got {len(parsed)}:\n{result.stdout}"
        )
    return parsed[0]


def write_report(path, data_dir, files, distance, runs, train, rows):
    methods = {}
    for method in METHODS:
        selected = [row for row in rows if row["method"] == method]
        if not selected:
            raise RuntimeError(f"No standalone benchmark results for {method}")
        methods[method] = {
            "rows": selected,
            "symbols": sum(int(row["wire_symbols"]) for row in selected),
            "bits": sum(int(row["orig_bits"]) for row in selected),
            "mining_seconds": sum(
                float(row["mining_ms_mean"]) * int(row["windows"]) / 1000.0
                for row in selected
            ),
        }

    def metric(method, column):
        return [float(row[column]) for row in methods[method]["rows"]]

    run_table = []
    for row in rows:
        windows = int(row["windows"])
        mining_total_ms = float(row["mining_ms_mean"]) * windows
        run_table.append(
            [
                row["seed"],
                row["method"],
                f"{int(row['orig_bits']):,}",
                f"{int(row['wire_symbols']):,}",
                f"{int(row['orig_bits']) / max(1, int(row['wire_symbols'])):.3f}",
                f"{float(row['ber']):.6f}",
                f"{float(row['mining_ms_mean']):.3f}",
                f"{mining_total_ms:,.3f}",
                f"{int(row['mem_bytes_max']):,}",
            ]
        )

    summary_table = []
    for method in METHODS:
        totals = methods[method]
        avg_symbols = totals["symbols"] / runs
        avg_bits = totals["bits"] / runs
        avg_mining_s = totals["mining_seconds"] / runs
        ber_values = metric(method, "ber")
        mining_values = metric(method, "mining_ms_mean")
        symbol_efficiency = [
            int(row["orig_bits"]) / max(1, int(row["wire_symbols"]))
            for row in methods[method]["rows"]
        ]
        summary_table.append(
            [
                method,
                f"{avg_bits:,.0f}",
                f"{totals['bits']:,}",
                f"{avg_symbols:,.0f}",
                f"{totals['symbols']:,}",
                f"{avg_mining_s:.3f}",
                f"{totals['mining_seconds']:.3f}",
                f"{statistics.mean(symbol_efficiency):.3f} ± "
                f"{statistics.pstdev(symbol_efficiency):.3f}",
                f"{statistics.mean(ber_values):.6f} ± {statistics.pstdev(ber_values):.6f}",
                f"{statistics.mean(mining_values):.3f} ± "
                f"{statistics.pstdev(mining_values):.3f}",
            ]
        )

    lines = [
        "STANDALONE CORE COMPARISON — no ns-3",
        "=" * 47,
        f"Data directory: {data_dir}",
        f"Data files ({len(files)}): {', '.join(files)}",
        (
            f"Previous-window training: {files[0]}; measured data: "
            f"{', '.join(files[1:])}"
            if train == "prev"
            else f"Training/data windows: {', '.join(files)}"
        ),
        f"Link distance: {distance:g} m",
        f"Paired runs: {runs} (seeds 1–{runs})",
        f"Training: {train}",
        "",
        "PER-RUN RESULTS",
        "-" * 47,
        format_table(
            [
                "Seed",
                "Method",
                "Data bits",
                "Transmitted symbols",
                "Input bits/symbol",
                "BER",
                "Mining ms/window",
                "Total mining ms",
                "Peak memory bytes",
            ],
            run_table,
        ),
        "",
        "FINAL COMPARISON",
        "-" * 47,
        "Data bits and symbols are cumulative across runs. Time columns are measured",
        "codebook-mining wall time; the standalone core does not simulate link airtime.",
        format_table(
            [
                "Method",
                "Data bits/run",
                "Total data bits",
                "Symbols/run",
                "Total symbols",
                "Mining s/run",
                "Total mining s",
                "Input bits/symbol (mean ± SD)",
                "BER (mean ± SD)",
                "Mining ms/window (mean ± SD)",
            ],
            summary_table,
        ),
    ]

    if "greedy" in methods and "proposed" in methods:
        greedy = methods["greedy"]
        proposed = methods["proposed"]

        def percent_change(candidate, baseline):
            if baseline == 0:
                return "n/a"
            return f"{(candidate - baseline) / baseline * 100:+.2f}%"

        lines.extend(
            [
                "",
                "PROPOSED CHANGE VS GREEDY",
                f"Total transmitted symbols: {percent_change(proposed['symbols'], greedy['symbols'])}",
                f"Total mining time:         "
                f"{percent_change(proposed['mining_seconds'], greedy['mining_seconds'])}",
            ]
        )
    lines.append("")

    output = os.path.abspath(path)
    os.makedirs(os.path.dirname(output) or ".", exist_ok=True)
    with open(output, "w", encoding="utf-8") as report:
        report.write("\n".join(lines))
    return output, "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(
        description="Compare greedy CSC and proposed Huffman using the standalone core."
    )
    parser.add_argument("--data", default="data/synth", help="Directory containing trace windows")
    parser.add_argument("--distance", type=float, default=4.0)
    parser.add_argument("--runs", type=int, default=5)
    parser.add_argument("--train", choices=("prev", "same"), default="prev")
    parser.add_argument("--csv-out", default="results/core_greedy_vs_proposed.csv")
    parser.add_argument("--text-out", default="results/core_greedy_vs_proposed.txt")
    options = parser.parse_args()

    if options.runs < 1:
        parser.error("--runs must be at least 1")
    data_dir = os.path.abspath(options.data)
    if not os.path.isdir(data_dir):
        parser.error(f"data directory does not exist: {options.data}")
    files = sorted(
        name
        for name in os.listdir(data_dir)
        if os.path.isfile(os.path.join(data_dir, name))
        and os.path.splitext(name)[1].lower() in (".bits", ".txt")
    )
    required_windows = 2 if options.train == "prev" else 1
    if len(files) < required_windows:
        parser.error(
            f"{options.data} contains {len(files)} supported window file(s); "
            f"training mode '{options.train}' needs at least {required_windows}."
        )
    if not os.path.isfile(BENCH):
        sys.exit(f"Standalone benchmark not found at {BENCH}; build it with `make core-test`.")

    rows = []
    try:
        for seed in range(1, options.runs + 1):
            for method in METHODS:
                rows.append(run_one(method, seed, data_dir, options.distance, options.train))
                print(f"Finished seed {seed}: {method}", flush=True)
    except (OSError, RuntimeError) as error:
        sys.exit(str(error))

    csv_output = os.path.abspath(options.csv_out)
    os.makedirs(os.path.dirname(csv_output) or ".", exist_ok=True)
    with open(csv_output, "w", newline="", encoding="utf-8") as result_file:
        writer = csv.DictWriter(result_file, fieldnames=rows[0].keys())
        writer.writeheader()
        writer.writerows(rows)

    text_output, report = write_report(
        options.text_out, data_dir, files, options.distance, options.runs, options.train, rows
    )
    print(f"\nWrote standalone CSV to {csv_output}")
    print(f"Wrote human-readable report to {text_output}\n")
    print(report)


if __name__ == "__main__":
    main()
