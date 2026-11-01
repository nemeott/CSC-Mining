# lifod-ns3

Adaptive Huffman compression and a greedy CSC baseline for LiFOD-style VLC experiments.
The C++ core runs standalone; an ns-3 adapter adds simulated scheduling, RNG streams, and
configurable link attributes.

## Quick start (Docker)

```bash
make image        # once: builds Ubuntu 22.04 + ns-3.40
make core-test    # standalone core build and unit tests, no ns-3
make synth        # synthetic traffic windows -> data/synth (smoke tests only)
make bench        # methods x distances CSV, no ns-3
make ns3-build    # copies the module into ns-3 and builds it
make ns3-run ARGS="--method=proposed --distance=4"
make ns3-compare DATA=data/my_trace DISTANCE=4 RUNS=5
make compare-core DATA=data/my_trace DISTANCE=4 RUNS=5  # standalone, no ns-3
make sweep        # seeds x methods x distances -> results/bench_sweep.csv
```

Without Docker, the core needs CMake and a C++17 compiler:
`cmake -S core -B build/core && cmake --build build/core && ctest --test-dir build/core --output-on-failure`.

## Layout

```
core/                      ns-3-free C++ implementation
  lifod-types.*            bitstream types and *.bits / binary-or-hex *.txt loading
  lifod-codec.*            CSC codec and adaptive Huffman build/encode/decode
  lifod-miner.*            greedy CSC baseline
  lifod-length.*           channel/device-based 2/4/6-bit symbol-width selection
  lifod-channel.h          Lambertian LOS + OOK BER model
  lifod-experiment.*       ProcessWindow(): code -> transmit model -> decode -> metrics
  bench/lifod_bench.cc     standalone CSV benchmark
  tests/test_core.cc       unit tests
ns3-module/lifod/          ns-3 wrapper; install_module.sh copies core/ into model/
scripts/                   data conversion, synthetic generation, sweeps, module install
data/                      input traffic windows (not committed)
```

## Methods

- `ook`: uncompressed OOK baseline.
- `greedy`: existing greedy CSC miner and its CSC codec baseline.
- `proposed`: build a Huffman codebook over fixed-width bit chunks. Channel SNR selects
  a 2-, 4-, or 6-bit input-symbol width; the device mining budget and `--max-symbol-width`
  can cap that width. The codebook is learned from the training window, and the next data
  window is encoded with it. If training has not observed a symbol, a unit pseudocount keeps
  it encodable.

The proposed method's SNR thresholds can be changed per ns-3 run with `--snrMidDb` (2-to-4
bits) and `--snrHighDb` (4-to-6 bits). The defaults are 8 dB and 12 dB. The resulting Huffman
codebook has `2^width` entries: 4, 16, or 64 respectively.

For `proposed`, `wire_symbols` counts Huffman-coded bits plus an estimated preamble containing
the symbol width, code lengths, and original bit count. The bit-error model flips coded bits;
decoding errors can affect the rest of a frame. `--frame-bits=0` treats the whole window as one
frame.

The adaptation thresholds and channel parameters are placeholders. Calibrate them against the
intended link and traces before interpreting performance numbers. The synthetic traffic is
deliberately structured and is for smoke testing only.

## Trace input

The loader accepts:

- `.bits`: raw bytes; each byte expands to eight bits, most-significant bit first.
- `.txt`: text containing binary digits (`0`/`1`) or hexadecimal bytes. Whitespace-separated
  hex values are treated as individual bytes, so `8` becomes `08`; `0x` prefixes are optional.
  A single compact hex string is also accepted as byte pairs. Hex is auto-detected if a digit
  above `1`, a letter `A`–`F`, or a `0x`/`0X` prefix appears. Prefix numeric-only hex such as
  `0x10`, since `10` alone is interpreted as binary.

Place files in a directory and pass that directory to `--data`, for example:
`./build/core/lifod_bench --data data/my_trace --methods proposed`.
If the source trace is a PCAP, use `scripts/pcap_to_windows.py` to convert it to raw `.bits`
windows first.

## ns-3 path

`LifodLink` wraps the same core: it schedules a window after its modeled compute delay and
airtime. `lifod-compare` prints a labeled human-readable summary by default; add `--format=csv`
for a machine-readable row, and `--header=true` to include the CSV header. The standalone
`ProcessWindow()` implementation is shared, so compression and BER logic are consistent between
the benchmark and ns-3.

`make ns3-compare DATA=data/my_trace DISTANCE=4 RUNS=5` rebuilds the ns-3 module if needed and
compares greedy CSC against proposed Huffman using paired seeds and previous-window training.
It writes per-run and summary rows to `results/greedy_vs_proposed.csv`, plus a readable report
to `results/greedy_vs_proposed.txt`. The report lists the trace files used, every run, average
and cumulative transmitted symbols and simulated time, and the final method comparison.
Override the report path with `REPORT=...`; the default follows `OUT` with a `.txt` extension.
The data directory must contain at least two `.bits` or `.txt` window files; the first window
has no prior training window. `make compare` remains an alias.

`make compare-core DATA=data/my_trace DISTANCE=4 RUNS=5` compares the same methods using
the standalone C++ core without running ns-3. It writes `results/core_greedy_vs_proposed.csv`
and a readable `results/core_greedy_vs_proposed.txt` report, including each run, the files
used, data/symbol totals, and measured mining time. This path does not simulate link airtime
or provide ns-3 simulated throughput; its compression gain and BER come directly from the core
benchmark. Override outputs with `CORE_OUT=...` and `CORE_REPORT=...`.
