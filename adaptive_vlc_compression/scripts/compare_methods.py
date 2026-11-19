#!/usr/bin/env python3
"""Run paired ns-3 comparisons of greedy CSC and proposed Huffman coding."""
import argparse
import csv
import os
import statistics
import subprocess
import sys


METHODS = ("greedy", "proposed")
NS3 = os.environ.get("NS3_DIR", "/opt/ns3")


def build_ns3():
    result = subprocess.run(
        [f"{NS3}/ns3", "build", "lifod-compare"],
        cwd=NS3,
        capture_output=True,
        text=True,
    )
    if result.returncode:
        raise RuntimeError(
            f"Could not build the ns-3 lifod-compare executable:\n{result.stdout}{result.stderr}"
        )


def run_one(method, seed, data_dir, distance, dimming=0.5):
    args = (
        f"lifod-compare --data={data_dir} --method={method} --distance={distance} "
        f"--dimming={dimming} "
        f"--seed={seed} --run=1 --trainOnPrev=true --format=csv --header=true"
    )
    command = [f"{NS3}/ns3", "run", args]
    result = subprocess.run(command, cwd=NS3, capture_output=True, text=True)
    if result.returncode and "Executable has not been built yet" in result.stderr:
        build_ns3()
        result = subprocess.run(command, cwd=NS3, capture_output=True, text=True)
    if result.returncode:
        raise RuntimeError(
            f"ns-3 failed for method={method}, seed={seed}:\n{result.stdout}{result.stderr}"
        )

    header = None
    row = None
    for line in result.stdout.splitlines():
        parsed = next(csv.reader([line]))
        if parsed and parsed[0] == "method":
            header = parsed
        elif parsed and parsed[0] == method and len(parsed) == 15:
            row = parsed
    if header is None or row is None:
        raise RuntimeError(f"Could not find CSV output for {method}, seed {seed}:\n{result.stdout}")
    return header, row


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


def write_text_report(path, data_dir, windows, distance, runs, header, rows, summaries):
    method_index = header.index("method")

    def value(row, column):
        return float(row[header.index(column) + 1])

    lines = [
        "GREEDY CSC vs PROPOSED HUFFMAN — ns-3 comparison",
        "=" * 52,
        f"Data directory: {data_dir}",
        f"Window files ({len(windows)}): {', '.join(windows)}",
        f"Link distance: {distance:g} m",
        f"Paired runs: {runs} (seeds 1–{runs})",
        "Training: previous window",
        "",
        "PER-RUN RESULTS",
        "-" * 52,
    ]
    run_rows = []
    for row in rows:
        seed = row[0]
        run = row[1:]
        run_rows.append(
            [
                seed,
                run[method_index],
                f"{int(value(row, 'wire_symbols')):,}",
                f"{value(row, 'sim_time_s'):.3f}",
                f"{value(row, 'throughput_bps') / 1000:.3f}",
                f"{value(row, 'goodput_bps') / 1000:.3f}",
                f"{value(row, 'ber'):.6f}",
                f"{value(row, 'mining_ms_mean'):.3f}",
            ]
        )
    lines.append(
        format_table(
            [
                "Seed",
                "Method",
                "Transmitted symbols",
                "Sim time (s)",
                "Throughput (kb/s)",
                "Goodput (kb/s)",
                "BER",
                "Mining (ms/window)",
            ],
            run_rows,
        )
    )

    summary_rows = []
    method_totals = {}
    metric_columns = (
        ("throughput_bps", 1000.0, "kb/s"),
        ("goodput_bps", 1000.0, "kb/s"),
        ("ber", 1.0, ""),
        ("mining_ms_mean", 1.0, "ms"),
    )
    for method, method_summary in summaries:
        selected = [row for row in rows if row[method_index + 1] == method]
        total_symbols = sum(value(row, "wire_symbols") for row in selected)
        total_time = sum(value(row, "sim_time_s") for row in selected)
        method_totals[method] = {
            "symbols": total_symbols,
            "time": total_time,
            "throughput": statistics.mean(value(row, "throughput_bps") for row in selected),
            "goodput": statistics.mean(value(row, "goodput_bps") for row in selected),
            "ber": statistics.mean(value(row, "ber") for row in selected),
            "mining": statistics.mean(value(row, "mining_ms_mean") for row in selected),
        }
        summary_values = {
            label: (mean, deviation, unit)
            for label, mean, deviation, unit in method_summary
        }

        def display(label, digits=3):
            mean, deviation, unit = summary_values[label]
            return f"{mean:.{digits}f} ± {deviation:.{digits}f}{' ' + unit if unit else ''}"

        summary_rows.append(
            [
                method,
                f"{total_symbols / runs:,.0f}",
                f"{total_symbols:,.0f}",
                f"{total_time / runs:.3f}",
                f"{total_time:.3f}",
                display("Throughput"),
                display("Goodput"),
                display("BER", 6),
                display("Mining time"),
            ]
        )

    lines.extend(
        [
            "",
            "FINAL COMPARISON",
            "-" * 52,
            "Totals are cumulative across all paired runs; per-run columns are averages.",
            format_table(
                [
                    "Method",
                    "Symbols/run",
                    "Total symbols",
                    "Time/run (s)",
                    "Total time (s)",
                    "Throughput (mean ± SD)",
                    "Goodput (mean ± SD)",
                    "BER (mean ± SD)",
                    "Mining ms/window (mean ± SD)",
                ],
                summary_rows,
            ),
        ]
    )
    if "greedy" in method_totals and "proposed" in method_totals:
        greedy = method_totals["greedy"]
        proposed = method_totals["proposed"]

        def percent_change(metric):
            baseline = greedy[metric]
            if baseline == 0:
                return "n/a"
            change = (proposed[metric] - baseline) / baseline * 100
            return f"{change:+.2f}%"

        lines.extend(
            [
                "",
                "PROPOSED CHANGE VS GREEDY",
                f"Total transmitted symbols: {percent_change('symbols')}",
                f"Total simulated time:      {percent_change('time')}",
                f"Throughput:                {percent_change('throughput')}",
                f"Goodput:                   {percent_change('goodput')}",
                f"BER:                       {percent_change('ber')}",
                f"Mining time:               {percent_change('mining')}",
            ]
        )
    lines.append("")

    output = os.path.abspath(path)
    os.makedirs(os.path.dirname(output) or ".", exist_ok=True)
    with open(output, "w", encoding="utf-8") as report_file:
        report_file.write("\n".join(lines))
    return output, "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(
        description="Compare greedy CSC and proposed Huffman with previous-window training."
    )
    parser.add_argument("--data", default="data/synth", help="Directory containing .bits/.txt windows")
    parser.add_argument("--distance", type=float, default=4.0, help="Link distance in meters")
    parser.add_argument("--runs", type=int, default=5, help="Paired RNG seeds to run")
    parser.add_argument("--out", default="results/greedy_vs_proposed.csv", help="Output CSV path")
    parser.add_argument(
        "--text-out",
        default="results/greedy_vs_proposed.txt",
        help="Human-readable text report path",
    )
    options = parser.parse_args()

    if options.runs < 1:
        parser.error("--runs must be at least 1")
    data_dir = os.path.abspath(options.data)
    if not os.path.isdir(data_dir):
        parser.error(f"data directory does not exist: {options.data}")
    windows = sorted(
        name for name in os.listdir(data_dir)
        if os.path.isfile(os.path.join(data_dir, name))
        and os.path.splitext(name)[1] in (".bits", ".txt")
    )
    if len(windows) < 2:
        parser.error(
            f"{options.data} contains {len(windows)} window file(s); "
            "TrainOnPrevious needs at least two windows. Split the trace into multiple "
            ".bits/.txt window files first."
        )

    rows = []
    header = None
    try:
        build_ns3()
        for seed in range(1, options.runs + 1):
            for method in METHODS:
                csv_header, row = run_one(method, seed, data_dir, options.distance)
                if header is not None and csv_header != header:
                    raise RuntimeError("ns-3 returned inconsistent CSV headers")
                header = csv_header
                rows.append([seed] + row)
                print(f"Finished seed {seed}: {method}", flush=True)
    except (OSError, RuntimeError) as error:
        sys.exit(str(error))

    method_index = header.index("method")
    summaries = []
    for method in METHODS:
        selected = [row for row in rows if row[method_index + 1] == method]
        method_summary = []
        for column, label in (
            ("throughput_bps", "Throughput"),
            ("goodput_bps", "Goodput"),
            ("ber", "BER"),
            ("mining_ms_mean", "Mining time"),
        ):
            values = [float(row[header.index(column) + 1]) for row in selected]
            mean = statistics.mean(values)
            deviation = statistics.pstdev(values)
            scale = 1000.0 if column in ("throughput_bps", "goodput_bps") else 1.0
            unit = "kb/s" if scale == 1000.0 else "ms" if column == "mining_ms_mean" else ""
            method_summary.append((label, mean / scale, deviation / scale, unit))
        summaries.append((method, method_summary))

    output = os.path.abspath(options.out)
    os.makedirs(os.path.dirname(output) or ".", exist_ok=True)
    output_header = [
        "record_type",
        "seed",
        *header,
        "summary_metric",
        "mean",
        "stddev",
        "unit",
    ]
    with open(output, "w", newline="") as result_file:
        writer = csv.writer(result_file)
        writer.writerow(output_header)
        for row in rows:
            writer.writerow(["run", *row, "", "", "", ""])
        for method, method_summary in summaries:
            for label, mean, deviation, unit in method_summary:
                summary_data = [""] * len(header)
                summary_data[method_index] = method
                writer.writerow(
                    ["summary", "", *summary_data, label, f"{mean:.3f}", f"{deviation:.3f}", unit]
                )

    text_output, report = write_text_report(
        options.text_out,
        data_dir,
        windows,
        options.distance,
        options.runs,
        header,
        rows,
        summaries,
    )
    print(f"\nWrote {len(rows)} run results and {len(METHODS) * 4} summary rows to {output}")
    for method, method_summary in summaries:
        print(f"\n{method}:")
        for label, mean, deviation, unit in method_summary:
            display_unit = f" {unit}" if unit else ""
            print(f"  {label}: Mean: {mean:.3f} ± Deviation: {deviation:.3f}{display_unit}")
    print(f"\nWrote human-readable report to {text_output}\n")
    print(report)


if __name__ == "__main__":
    main()
