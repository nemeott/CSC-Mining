#!/usr/bin/env python3
"""Generate synthetic packet-like traffic windows (*.bits) so the pipeline runs without the
SIGCOMM17 / CAIDA19 traces. Structured enough that mining finds savings; NOT a substitute
for the real traces in any reported result."""
import argparse
import os
import random

WORDS = [b"GET /index.html HTTP/1.1\r\n", b"Host: example.com\r\n", b"User-Agent: Mozilla/5.0\r\n",
         b"Content-Type: text/html\r\n", b"Connection: keep-alive\r\n", b"\r\n\r\n"]


def packet(rng, seq):
    hdr = bytearray()
    hdr += bytes([0x00, 0x1b, 0x21, 0x3a, 0x4c, 0x5d, 0x00, 0x0c, 0x29, 0x11, 0x22, 0x33, 0x08, 0x00])
    hdr += bytes([0x45, 0x00]) + rng.randrange(40, 1500).to_bytes(2, "big")
    hdr += bytes([0x00, 0x00, 0x40, 0x00, 0x40, 0x06, 0x00, 0x00, 192, 168, 1, 10, 192, 168, 1, 20])
    hdr += rng.randrange(1024, 65535).to_bytes(2, "big") + (80).to_bytes(2, "big")
    hdr += seq.to_bytes(4, "big") + bytes([0, 0, 0, 0, 0x50, 0x18, 0x20, 0x00, 0, 0, 0, 0])
    kind = rng.random()
    if kind < 0.35:
        body = b"".join(rng.choice(WORDS) for _ in range(rng.randrange(2, 8)))
    elif kind < 0.55:
        body = bytes(rng.randrange(40, 400))          # zero padding
    elif kind < 0.7:
        body = bytes(rng.choice([0x00, 0xFF, 0x55, 0xAA]) for _ in range(rng.randrange(20, 200)))
    else:
        body = bytes(rng.randrange(256) for _ in range(rng.randrange(20, 300)))  # incompressible
    return bytes(hdr) + body


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default="data/synth")
    ap.add_argument("--windows", type=int, default=24)
    ap.add_argument("--window-bytes", type=int, default=4096)
    ap.add_argument("--seed", type=int, default=1)
    a = ap.parse_args()

    rng = random.Random(a.seed)
    os.makedirs(a.out, exist_ok=True)
    seq = 0
    for w in range(a.windows):
        buf = bytearray()
        while len(buf) < a.window_bytes:
            buf += packet(rng, seq)
            seq += 1
        with open(os.path.join(a.out, f"window_{w:05d}.bits"), "wb") as f:
            f.write(bytes(buf[: a.window_bytes]))
    print(f"wrote {a.windows} windows of {a.window_bytes} bytes to {a.out}")


if __name__ == "__main__":
    main()
