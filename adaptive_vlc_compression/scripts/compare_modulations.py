import argparse
import csv
import math
import os
import statistics
import sys

from compare_methods import METHODS, build_ns3, format_table, run_one


ALL_METHODS = ("ook", "optimal", "vppm", *METHODS)
METRICS = (
    ("throughput_bps", "Throughput", 1000.0, "kb/s"),
    ("goodput_bps", "Goodput", 1000.0, "kb/s"),
    ("ber", "BER", 1.0, ""),
    ("mining_ms_mean", "Mining time", 1.0, "ms"),
)


def write_text_report(path, data_dir, windows, distances, dimmings, runs, header, rows, summaries):
    method_index = header.index("method")
    distance_index = header.index("distance_m")
    dimming_index = header.index("dimming")

    def value(row, column):
        return float(row[header.index(column) + 1])

    lines = [
        "ALL MODULATION SCHEMES — ns-3 comparison",
        "=" * 48,
        f"Data directory: {data_dir}",
        f"Window files ({len(windows)}): {', '.join(windows)}",
        f"Distances: {', '.join(f'{distance:g}' for distance in distances)} m",
        f"Dimming levels: {', '.join(f'{dimming:g}' for dimming in dimmings)}",
        f"Runs per configuration: {runs} (seeds 1–{runs})",
        "Training: previous window",
        "",
        "PER-RUN RESULTS",
        "-" * 48,
    ]
    run_rows = [
        [
            row[0],
            row[method_index + 1],
            f"{float(row[distance_index + 1]):g}",
            f"{float(row[dimming_index + 1]):g}",
            f"{int(value(row, 'wire_symbols')):,}",
            f"{value(row, 'sim_time_s'):.3f}",
            f"{value(row, 'throughput_bps') / 1000:.3f}",
            f"{value(row, 'goodput_bps') / 1000:.3f}",
            f"{value(row, 'ber'):.6f}",
            f"{value(row, 'mining_ms_mean'):.3f}",
        ]
        for row in rows
    ]
    lines.append(
        format_table(
            [
                "Seed",
                "Method",
                "Distance (m)",
                "Dimming",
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
    lines.extend(["", "CONFIGURATION SUMMARIES", "-" * 48])
    summary_rows = []
    for (method, distance, dimming), metrics in summaries:
        summary_rows.append(
            [
                method,
                f"{distance:g}",
                f"{dimming:g}",
                *[
                    f"{mean:.{6 if label == 'BER' else 3}f} ± "
                    f"{deviation:.{6 if label == 'BER' else 3}f}"
                    f"{' ' + unit if unit else ''}"
                    for label, mean, deviation, unit in metrics
                ],
            ]
        )
    lines.append(
        format_table(
            [
                "Method",
                "Distance (m)",
                "Dimming",
                "Throughput (mean ± SD)",
                "Goodput (mean ± SD)",
                "BER (mean ± SD)",
                "Mining time (mean ± SD)",
            ],
            summary_rows,
        )
    )

    summary_lookup = {
        key: {label: (mean, deviation) for label, mean, deviation, _ in metrics}
        for key, metrics in summaries
    }

    def transition_rows(axis, direction):
        levels = sorted(
            distances if axis == "distance" else dimmings,
            reverse=direction == "down",
        )
        fixed_levels = dimmings if axis == "distance" else distances
        rows_for_table = []
        for fixed in fixed_levels:
            for method in ALL_METHODS:
                for start, end in zip(levels, levels[1:]):
                    start_key = (method, start, fixed) if axis == "distance" else (method, fixed, start)
                    end_key = (method, end, fixed) if axis == "distance" else (method, fixed, end)
                    start_metrics = summary_lookup[start_key]
                    end_metrics = summary_lookup[end_key]

                    def format_change(label):
                        start_mean, start_sd = start_metrics[label]
                        end_mean, end_sd = end_metrics[label]
                        return (
                            f"{start_mean:.3f} -> {end_mean:.3f} "
                            f"({end_mean - start_mean:+.3f})"
                        ), (
                            f"{start_sd:.3f} -> {end_sd:.3f} "
                            f"({end_sd - start_sd:+.3f})"
                        )

                    throughput_mean, throughput_sd = format_change("Throughput")
                    goodput_mean, goodput_sd = format_change("Goodput")
                    rows_for_table.append(
                        [
                            method,
                            f"{fixed:g}",
                            f"{start:g} -> {end:g}",
                            throughput_mean,
                            throughput_sd,
                            goodput_mean,
                            goodput_sd,
                        ]
                    )
        return rows_for_table

    lines.extend(["", "ADJACENT-CONFIGURATION TRENDS", "-" * 48])
    for axis, direction, heading, fixed_header, transition_header in (
        ("dimming", "down", "Dimming decreases (distance fixed)", "Distance (m)", "Dimming"),
        ("dimming", "up", "Dimming increases (distance fixed)", "Distance (m)", "Dimming"),
        ("distance", "up", "Distance increases (dimming fixed)", "Dimming", "Distance (m)"),
        ("distance", "down", "Distance decreases (dimming fixed)", "Dimming", "Distance (m)"),
    ):
        trend_rows = transition_rows(axis, direction)
        if not trend_rows:
            continue
        lines.extend(
            [
                "",
                heading,
                "Values are mean or SD in kb/s: start -> end (change).",
                format_table(
                    [
                        "Method",
                        fixed_header,
                        transition_header,
                        "Throughput mean",
                        "Throughput SD",
                        "Goodput mean",
                        "Goodput SD",
                    ],
                    trend_rows,
                ),
            ]
        )

    ranking = []
    for (method, distance, dimming), metrics in summaries:
        metric_values = {label: mean for label, mean, _, _ in metrics}
        throughput = metric_values["Throughput"]
        goodput = metric_values["Goodput"]
        mining_time = metric_values["Mining time"]
        mining_speed = 1000.0 / mining_time if mining_time > 0 else math.inf
        goodput_percentage = 100.0 * goodput / throughput if throughput > 0 else None
        ranking.append(
            (
                method,
                distance,
                dimming,
                throughput,
                goodput,
                mining_time,
                mining_speed,
                goodput_percentage,
            )
        )
    ranking.sort(
        key=lambda result: (
            -result[3],
            -result[4],
            -result[6],
        )
    )
    lines.extend(["", "FINAL CONFIGURATION RANKING", "-" * 48])
    lines.append(
        "Ranked 1st to last by mean throughput (highest), then mean goodput "
        "(highest), then mining speed (highest; 1000 / mining ms per window)."
    )
    ranking_rows = [
        [
            str(index),
            method,
            f"{distance:g}",
            f"{dimming:g}",
            f"{throughput:.3f}",
            f"{goodput:.3f}",
            "n/a" if goodput_percentage is None else f"{goodput_percentage:.3f}%",
            f"{mining_time:.3f}",
            "inf" if math.isinf(mining_speed) else f"{mining_speed:.3f}",
        ]
        for index, (
            method,
            distance,
            dimming,
            throughput,
            goodput,
            mining_time,
            mining_speed,
            goodput_percentage,
        )
        in enumerate(ranking, start=1)
    ]
    lines.append(
        format_table(
            [
                "Rank",
                "Method",
                "Distance (m)",
                "Dimming",
                "Mean throughput (kb/s)",
                "Mean goodput (kb/s)",
                "Goodput / throughput (%)",
                "Mean mining time (ms/window)",
                "Mining speed (windows/s)",
            ],
            ranking_rows,
        )
    )
    lines.append("")

    output = os.path.abspath(path)
    os.makedirs(os.path.dirname(output) or ".", exist_ok=True)
    with open(output, "w", encoding="utf-8") as report_file:
        report_file.write("\n".join(lines))
    return output, "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(
        description="Compare OOK, VPPM, optimal CSC, greedy CSC, and proposed Huffman across distances and dimming levels."
    )
    parser.add_argument(
        "--data",
        default="data/SIGGCOM17_windows",
        help="Directory containing trace windows",
    )
    parser.add_argument("--distances", nargs="+", type=float, default=[1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 15.0])
    parser.add_argument("--dimmings", nargs="+", type=float, default=[0.01, 0.25, 0.5, 0.75, 1.0])
    parser.add_argument("--runs", type=int, default=5, help="Paired RNG seeds per configuration")
    parser.add_argument("--out", default="compare_results/modulation_comparison.csv", help="Output CSV path")
    parser.add_argument(
        "--text-out",
        default="compare_results/dimming_and_distance_comparison.txt",
        help="Human-readable text report path",
    )
    options = parser.parse_args()

    if options.runs < 1:
        parser.error("--runs must be at least 1")
    if any(not math.isfinite(distance) or distance < 0.01 for distance in options.distances):
        parser.error("all distances must be finite and at least 0.01 m")
    if any(
        not math.isfinite(dimming) or not 0.01 <= dimming <= 1.0
        for dimming in options.dimmings
    ):
        parser.error("all dimming levels must be in [0.01, 1]")
    data_dir = os.path.abspath(options.data)
    if not os.path.isdir(data_dir):
        parser.error(f"data directory does not exist: {options.data}")
    windows = sorted(
        name
        for name in os.listdir(data_dir)
        if os.path.isfile(os.path.join(data_dir, name))
        and os.path.splitext(name)[1] in (".bits", ".txt")
    )
    if len(windows) < 2:
        parser.error(
            f"{options.data} contains {len(windows)} window file(s); "
            "TrainOnPrevious needs at least two .bits/.txt windows."
        )

    rows = []
    header = None
    try:
        build_ns3()
        for distance in options.distances:
            for dimming in options.dimmings:
                for seed in range(1, options.runs + 1):
                    for method in ALL_METHODS:
                        csv_header, row = run_one(method, seed, data_dir, distance, dimming)
                        if header is not None and csv_header != header:
                            raise RuntimeError("ns-3 returned inconsistent CSV headers")
                        header = csv_header
                        rows.append([seed] + row)
                        print(
                            f"Finished distance {distance:g} m, dimming {dimming:g}, "
                            f"seed {seed}: {method}",
                            flush=True,
                        )
    except (OSError, RuntimeError) as error:
        sys.exit(str(error))

    method_index = header.index("method")
    distance_index = header.index("distance_m")
    dimming_index = header.index("dimming")
    summaries = []
    for method in ALL_METHODS:
        for distance in options.distances:
            for dimming in options.dimmings:
                selected = [
                    row
                    for row in rows
                    if row[method_index + 1] == method
                    and float(row[distance_index + 1]) == distance
                    and float(row[dimming_index + 1]) == dimming
                ]
                summary = []
                for column, label, scale, unit in METRICS:
                    values = [float(row[header.index(column) + 1]) / scale for row in selected]
                    summary.append(
                        (label, statistics.mean(values), statistics.pstdev(values), unit)
                    )
                summaries.append(((method, distance, dimming), summary))

    output = os.path.abspath(options.out)
    os.makedirs(os.path.dirname(output) or ".", exist_ok=True)
    output_header = ["record_type", "seed", *header, "summary_metric", "mean", "stddev", "unit"]
    with open(output, "w", newline="", encoding="utf-8") as result_file:
        writer = csv.writer(result_file)
        writer.writerow(output_header)
        for row in rows:
            writer.writerow(["run", *row, "", "", "", ""])
        for (method, distance, dimming), summary in summaries:
            for label, mean, deviation, unit in summary:
                summary_data = [""] * len(header)
                summary_data[method_index] = method
                summary_data[distance_index] = f"{distance:g}"
                summary_data[dimming_index] = f"{dimming:g}"
                writer.writerow(
                    [
                        "summary",
                        "",
                        *summary_data,
                        label,
                        f"{mean:.3f}",
                        f"{deviation:.3f}",
                        unit,
                    ]
                )

    text_output, report = write_text_report(
        options.text_out,
        data_dir,
        windows,
        options.distances,
        options.dimmings,
        options.runs,
        header,
        rows,
        summaries,
    )
    print(
        f"\nWrote {len(rows)} run results and "
        f"{len(summaries) * len(METRICS)} summary rows to {output}"
    )
    print(f"Wrote human-readable report to {text_output}\n")
    print(report)


if __name__ == "__main__":
    main()
