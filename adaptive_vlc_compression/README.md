# LiFOD ns-3 VLC simulator

Adaptive Huffman compression and a greedy CSC baseline for VLC experiments. Simulations run
through ns-3 and use the pinned Aldalbahias/VLC module for channel calculations.

## Quick start

```bash
make image
make start
make test
make synth
make ns3-run ARGS="--method=proposed --distance=4"
make ns3-compare DATA=data/my_trace DISTANCE=4 RUNS=5
make compare-modulations *work in progress stil*
```

`make test` builds the ns-3 modules and runs a two-distance VLC backend smoke test.
`make test-optimal-adaptive` sweeps optimal CSC mining across distances, dimming levels, and
SNR threshold pairs, checks that the reported selected pattern width matches the thresholds,
and writes a per-run CSV plus a text report ranking the best threshold for each distance/dimming
by goodput divided by throughput. The report includes measured SNR, thresholds, CSC length,
throughput, goodput percentage, and mining speed. Regenerate the text report from an existing CSV
without running ns-3 using
`python scripts/test_optimal_adaptive.py --report-only --out compare_results/optimal_adaptive_length_test.csv`.
Override the test matrix with `OPTIMAL_ADAPTIVE_ARGS`, for example:
`make test-optimal-adaptive OPTIMAL_ADAPTIVE_ARGS="--distances 2 4 --dimmings 0.25 0.75 --thresholds 12:8 25:15 40:30"`.
`make synth` creates synthetic bit-window inputs for smoke testing; use real traces for
meaningful results.
`make start` starts docker desktop to start project building.

## Layout

```
core/                      shared compression and experiment sources compiled into the ns-3 module
ns3-module/lifod/          LiFOD ns-3 link adapter and simulation example
ns3-module/vlcnew/         CMake definition for the upstream VLC module
scripts/                   module installer, VLC smoke test, trace conversion and comparisons
data/                      trace windows
```

The shared sources under `core/` are required by the LiFOD ns-3 module; they are not built or
tested as a standalone library. The old standalone channel model has been removed; only its
dimming-based `DataSymbolFraction()` helper remains in the experiment code. ns-3 and
Aldalbahias/VLC are fetched by the Docker build, with VLC pinned to commit
`6e33f5a18365d6e3e0a9f894a9d225617ada982a`.

## Methods

- `ook`: uncompressed OOK baseline.
- `vppm`: uncompressed variable pulse-position modulation baseline. The ns-3 receiver
  uses the upstream VLC module's `SetModulationScheme = 2` setting, with receiver
  `DutyCycle` set to the configured dimming level.
- `greedy`: ns-3's C++ implementation follows the multi-round miner in the repository-root
  `csc_miner.cpp` (which `main.cpp` invokes). It uses the same non-overlapping match counting,
  original-window bonus threshold, and stable pattern tie-breaking, then encodes with the
  optimal CSC/literal DP. By default it considers all 124 patterns (lengths 2–6), with the same
  0.10 original-window threshold; `--maxLen`, `--maxCscs`, and `--minBonusRatio` can still
  restrict mining for experiments. Created in Pyton by Xiao in 2019. Transcribed to C++ by Nathan Emeott in 2026.
- `proposed`: adaptive Huffman coding over fixed-width bit chunks. SNR selects a 2-, 4-, or
  6-bit input-symbol width; the device mining budget and `--maxSymbolWidth` can cap it.
  The codebook is learned from the training window. Unseen symbols remain encodable.

For `proposed`, `wire_symbols` includes Huffman-coded bits and an estimated codebook preamble.
The VLC module supplies SNR and BER; the ns-3 adapter models transmission airtime and bit errors.
The adaptation thresholds and VLC module parameters should be calibrated for the intended link
before interpreting performance numbers.
Dimming is applied to both the transmitter duty signal and the VLC receiver duty-cycle parameter.
Non-VPPM methods use [DataSymbolFraction()](/C:/Users/wacli/OneDrive/Documents/GitHub/CSC-Mining/adaptive_vlc_compression/core/lifod-experiment.cc:38)
as a linear sensitivity model, with values below 5% clamped to 5%. VPPM retains the nominal symbol
rate because it encodes data in pulse position; its dimming effect is represented by the VLC BER model.

## Trace input

The loader accepts:

- `.bits`: raw bytes, expanded most-significant bit first.
- `.txt`: binary digits (`0`/`1`) or hexadecimal bytes. Whitespace-separated hex values are
  treated as individual bytes; `0x` prefixes are optional. A compact hex string is read in byte
  pairs. Prefix numeric-only hex such as `0x10`, since `10` alone is interpreted as binary.

Pass a directory of trace windows using `--data`, for example:
`make ns3-run DATA=data/my_trace ARGS="--method=proposed --distance=4"`.
For PCAP input, convert it to windows with `scripts/pcap_to_windows.py`.

## ns-3 workflow

`LifodLink` gets channel SNR and BER from Aldalbahias/VLC, then schedules each window after its
modeled compute delay and airtime. `lifod-compare` prints a human-readable report by default;
add `--format=csv` and `--header=true` for machine-readable output.

`make ns3-compare DATA=data/my_trace DISTANCE=4 RUNS=5` compares greedy CSC and proposed Huffman
with paired seeds and previous-window training. It writes per-run and summary rows to
`results/greedy_vs_proposed.csv` and a report to `results/greedy_vs_proposed.txt`. The input
directory must contain at least two `.bits` or `.txt` windows.

`make compare-modulations` compares all implemented methods (`ook`, `greedy`, and `proposed`)
on `data/SIGCOMM1_windows` by default, using distances `1-10 and 15` metres and dimming levels
`0.01, 0.25 0.5 0.75, 1`. Override these with `MODULATION_DATA`, `DISTANCES`, and `DIMMINGS`, and use `WORK IN PROGRESS`
`RUNS` to set the number of paired seeds. It writes per-run and per-configuration summary rows
to `compare_results/modulation_comparison.csv` and the matching readable report to
`compare_results/modulation_comparison.txt`. The trace directory must contain at least two `.bits` or
`.txt` windows.
