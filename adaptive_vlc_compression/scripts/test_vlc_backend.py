#!/usr/bin/env python3
"""Smoke-test the ns-3 link with SNR calculated by Aldalbahias/VLC."""
import argparse
import csv
import math
import os
import subprocess
import tempfile


def run_case(ns3_dir, data_dir, distance):
    args = (
        f"lifod-compare --data={data_dir} --method=proposed --distance={distance} "
        "--trainOnPrev=true --format=csv --header=true"
    )
    result = subprocess.run(
        [os.path.join(ns3_dir, "ns3"), "run", args],
        cwd=ns3_dir,
        capture_output=True,
        text=True,
        check=False,
    )
    if result.returncode:
        raise RuntimeError(f"ns-3 failed at {distance:g} m:\n{result.stdout}{result.stderr}")

    header = None
    row = None
    for line in result.stdout.splitlines():
        fields = next(csv.reader([line]))
        if fields and fields[0] == "method":
            header = fields
        elif fields and fields[0] == "proposed":
            row = fields
    if header is None or row is None:
        raise RuntimeError(f"Could not find ns-3 CSV output at {distance:g} m:\n{result.stdout}")

    snr_db = float(row[header.index("snr_db")])
    if not math.isfinite(snr_db):
        raise RuntimeError(f"VLC returned a non-finite SNR at {distance:g} m: {snr_db}")
    return snr_db


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--ns3-dir", default=os.environ.get("NS3_DIR", "/opt/ns3"))
    args = parser.parse_args()

    window = bytes(range(256)) * 2
    with tempfile.TemporaryDirectory(prefix="lifod-vlc-test-") as data_dir:
        for index, contents in enumerate((window, window[::-1])):
            with open(os.path.join(data_dir, f"window_{index:02d}.bits"), "wb") as trace:
                trace.write(contents)

        near_snr = run_case(args.ns3_dir, data_dir, 2.0)
        far_snr = run_case(args.ns3_dir, data_dir, 4.0)

    if near_snr <= far_snr:
        raise RuntimeError(
            f"VLC SNR did not decrease with distance: 2 m={near_snr:g} dB, "
            f"4 m={far_snr:g} dB"
        )
    if not (30 <= near_snr <= 40 and 18 <= far_snr <= 27):
        raise RuntimeError(
            f"Unexpected VLC SNR for the configured reference link: "
            f"2 m={near_snr:g} dB, 4 m={far_snr:g} dB"
        )
    print(f"Aldalbahias/VLC ns-3 backend passed: SNR 2 m={near_snr:.3f} dB, 4 m={far_snr:.3f} dB")


if __name__ == "__main__":
    main()
