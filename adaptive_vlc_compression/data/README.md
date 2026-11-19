# data/

Put trace windows here as either `*.bits` files (raw bytes, MSB first) or `*.txt` files
containing binary (`0`/`1`) or whitespace-separated hexadecimal byte values, one directory per
trace. In hex mode, each value is one byte (`8` is padded to `08`); `0x` prefixes are optional.
A single compact hex string is read in byte pairs. Hex is auto-detected; prefix numeric-only hex
with `0x` (e.g. `0x10`) because otherwise digits `0` and `1` are treated as binary.

- `data/synth/`    from `make synth` (synthetic, for smoke tests only)
- `data/sigcomm17/` from `scripts/pcap_to_windows.py`
- `data/caida19/`   from `scripts/pcap_to_windows.py`

Traces are not committed (see .gitignore).
