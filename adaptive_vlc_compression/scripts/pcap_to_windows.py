#!/usr/bin/env python3
"""Convert a classic .pcap (optionally .gz) into fixed-size bit windows (*.bits, MSB first).

    scripts/pcap_to_windows.py trace.pcap.gz --out data/caida19 --window-bytes 4096 --mode payload

--mode payload : transport payload only
--mode ip      : full IP packet (headers + payload)
Match whatever LiFOD's evaluation used; this choice changes the achievable gain a lot.
pcapng input: convert first with `editcap -F pcap in.pcapng out.pcap`.
"""
import argparse
import gzip
import os
import struct
import sys


def open_any(path):
    return gzip.open(path, "rb") if path.endswith(".gz") else open(path, "rb")


def packets(f):
    gh = f.read(24)
    if len(gh) < 24:
        raise SystemExit("not a pcap file")
    magic = gh[:4]
    if magic in (b"\xd4\xc3\xb2\xa1", b"\x4d\x3c\xb2\xa1"):
        end = "<"
    elif magic in (b"\xa1\xb2\xc3\xd4", b"\xa1\xb2\x3c\x4d"):
        end = ">"
    else:
        raise SystemExit("unsupported capture format (pcapng?) - convert with editcap -F pcap")
    linktype = struct.unpack(end + "I", gh[20:24])[0]
    while True:
        ph = f.read(16)
        if len(ph) < 16:
            return
        _, _, incl, _ = struct.unpack(end + "IIII", ph)
        data = f.read(incl)
        if len(data) < incl:
            return
        yield linktype, data


def ip_part(linktype, data):
    if linktype == 1 and len(data) >= 14:      # Ethernet
        et = struct.unpack("!H", data[12:14])[0]
        off = 14
        if et == 0x8100 and len(data) >= 18:   # VLAN
            et = struct.unpack("!H", data[16:18])[0]
            off = 18
        return data[off:] if et == 0x0800 else None
    if linktype in (101, 12, 14):              # raw IP
        return data
    if linktype == 113 and len(data) >= 16:   # Linux cooked
        return data[16:]
    return None


def payload_of(ip):
    if len(ip) < 20 or (ip[0] >> 4) != 4:
        return b""
    ihl = (ip[0] & 0x0F) * 4
    proto = ip[9]
    t = ip[ihl:]
    if proto == 6 and len(t) >= 20:
        return t[(t[12] >> 4) * 4:]
    if proto == 17 and len(t) >= 8:
        return t[8:]
    return b""


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("pcap")
    ap.add_argument("--out", required=True)
    ap.add_argument("--window-bytes", type=int, default=4096)
    ap.add_argument("--max-windows", type=int, default=64)
    ap.add_argument("--mode", choices=["payload", "ip"], default="payload")
    a = ap.parse_args()

    os.makedirs(a.out, exist_ok=True)
    buf = bytearray()
    n = 0
    with open_any(a.pcap) as f:
        for lt, data in packets(f):
            ip = ip_part(lt, data)
            if ip is None:
                continue
            buf += payload_of(ip) if a.mode == "payload" else ip
            while len(buf) >= a.window_bytes:
                with open(os.path.join(a.out, f"window_{n:05d}.bits"), "wb") as w:
                    w.write(bytes(buf[: a.window_bytes]))
                del buf[: a.window_bytes]
                n += 1
                if n >= a.max_windows:
                    print(f"wrote {n} windows to {a.out}")
                    return
    print(f"wrote {n} windows to {a.out}", file=sys.stderr)


if __name__ == "__main__":
    main()
