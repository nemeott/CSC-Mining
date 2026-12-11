#!/usr/bin/env python3

import argparse
import csv
import math
import os
import statistics
from collections import defaultdict

import matplotlib.pyplot as plt
def mean_sd(rows, column):
    values = [float(row[column]) for row in rows]
    return statistics.mean(values), statistics.pstdev(values)


def load_runs(path):
    with open(path, newline="", encoding="utf-8") as source:
        rows = list(csv.DictReader(source))

    runs = [row for row in rows if row["record_type"] == "run"]
    if not runs:
        raise ValueError(f"No run rows found in {path}")
    return runs


def summarize(runs):
    grouped = defaultdict(list)
    for row in runs:
        key = (
            row["method"],
            float(row["distance_m"]),
            float(row["dimming"]),
        )
        grouped[key].append(row)

    summary = {}
    for key, rows in grouped.items():
        goodput_mean, goodput_sd = mean_sd(rows, "goodput_bps")
        throughput_mean, throughput_sd = mean_sd(rows, "throughput_bps")
        ber_mean, ber_sd = mean_sd(rows, "ber")
        summary[key] = {
            "goodput_mean": goodput_mean / 1000.0,
            "goodput_sd": goodput_sd / 1000.0,
            "throughput_mean": throughput_mean / 1000.0,
            "throughput_sd": throughput_sd / 1000.0,
            "ber_mean": ber_mean,
            "ber_sd": ber_sd,
        }
    return summary


def format_level(value):
    return f"{value:g}"


def plot_heatmaps(summary, out_dir):
    methods = sorted({key[0] for key in summary})
    distances = sorted({key[1] for key in summary}, reverse=True)
    dimmings = sorted({key[2] for key in summary})

    values = [item["goodput_mean"] for item in summary.values()]
    minimum = min(values)
    maximum = max(values)

    fig, axes = plt.subplots(
        1,
        len(methods),
        figsize=(4.2 * len(methods), 7.2),
        constrained_layout=True,
        squeeze=False,
    )

    for ax, method in zip(axes[0], methods):
        matrix = [
            [
                summary.get((method, distance, dimming), {}).get("goodput_mean", math.nan)
                for dimming in dimmings
            ]
            for distance in reversed(distances)
        ]

        image = ax.imshow(
            matrix,
            origin="upper",
            aspect="auto",
            cmap="viridis",
            vmin=minimum,
            vmax=maximum,
        )

        ax.set_title(method)
        ax.set_xticks(range(len(dimmings)), [format_level(value) for value in dimmings])
        ax.set_yticks(range(len(distances)), [format_level(value) for value in reversed(distances)])

        ax.set_xlabel("Dimming")
        ax.set_ylabel("Distance (m)")

        for row_index, row in enumerate(matrix):
            for column_index, value in enumerate(row):
                if not math.isnan(value):
                    ax.text(
                        column_index,
                        row_index,
                        f"{value:.0f}",
                        ha="center",
                        va="center",
                        fontsize=7,
                        color="white" if value < (minimum + maximum) / 2 else "black",
                    )

    fig.colorbar(
        image,
        ax=axes,
        shrink=0.82,
        label="Mean goodput (kb/s)",
    )

    base = os.path.join(out_dir, "goodput_heatmaps")
    fig.savefig(base + ".png", dpi=180)
    fig.savefig(base + ".pdf")
    plt.close(fig)
    return base


def plot_distance_lines(summary, out_dir):
    methods = sorted({key[0] for key in summary})
    distances = sorted({key[1] for key in summary})
    dimmings = sorted({key[2] for key in summary})

    fig, axes = plt.subplots(
        1,
        len(dimmings),
        figsize=(4.6 * len(dimmings), 5.2),
        constrained_layout=True,
        squeeze=False,
        sharex=True,
        sharey=True,
    )

    for ax, dimming in zip(axes[0], dimmings):
        for method in methods:
            points = [
                summary.get((method, distance, dimming))
                for distance in distances
            ]
            values = [
                point["goodput_mean"] if point is not None else math.nan
                for point in points
            ]
            errors = [
                point["goodput_sd"] if point is not None else 0.0
                for point in points
            ]
            ax.errorbar(
                distances,
                values,
                yerr=errors,
                marker="o",
                capsize=3,
                label=method,
            )

        ax.set_title(f"Dimming {format_level(dimming)}")
        ax.set_xlabel("Distance (m)")
        ax.grid(alpha=0.25)

    axes[0, 0].set_ylabel("Mean goodput (kb/s)")
    axes[0, -1].legend(loc="best")

    base = os.path.join(out_dir, "goodput_vs_distance")
    fig.savefig(base + ".png", dpi=180)
    fig.savefig(base + ".pdf")
    plt.close(fig)
    return base


def main():
    parser = argparse.ArgumentParser(
        description="Plot goodput versus distance and dimming for each VLC method."
    )
    parser.add_argument(
        "--csv",
        default="compare_results/modulation_comparison.csv",
        help="modulation comparison CSV",
    )
    parser.add_argument(
        "--out-dir",
        default="compare_results/graphs",
        help="directory for PNG and PDF graphs",
    )
    args = parser.parse_args()

    os.makedirs(args.out_dir, exist_ok=True)
    summary = summarize(load_runs(args.csv))
    heatmap = plot_heatmaps(summary, args.out_dir)
    distance = plot_distance_lines(summary, args.out_dir)
    print(f"Wrote {heatmap}.png and {heatmap}.pdf")
    print(f"Wrote {distance}.png and {distance}.pdf")


if __name__ == "__main__":
    main()
