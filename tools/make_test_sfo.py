#!/usr/bin/env python3
"""Write a minimal param.sfo file (TITLE_ID + TITLE string entries).

SFO format: magic "\\0PSF" (0x00505346), then a header (key table offset,
data table offset, entry count), then entries (key offset, data format,
parameter length, max length, data offset), then key/data tables.
Only string values (format 0x0402) are written here — the same subset
src/frontend/gamelist.cpp reads.

Usage: make_test_sfo.py --out param.sfo --title-id CUSA00001 --title "Test Game"
"""
import argparse
import struct


def build_sfo(title_id: str, title: str) -> bytes:
    entries = [("TITLE_ID", title_id), ("TITLE", title)]
    # Key table: NUL-terminated key strings, in entry order.
    keys = b"".join(k.encode() + b"\x00" for k, _ in entries)
    # Data table: NUL-terminated value strings.
    data = b"".join(v.encode() + b"\x00" for _, v in entries)

    header_size = 20
    entry_size = 16
    key_table_off = header_size + entry_size * len(entries)
    data_table_off = key_table_off + len(keys)

    out = bytearray()
    out += struct.pack("<I", 0x00505346)  # magic "\0PSF"
    out += struct.pack("<I", 0x00000101)  # version
    out += struct.pack("<I", key_table_off)
    out += struct.pack("<I", data_table_off)
    out += struct.pack("<I", len(entries))

    key_off = 0
    data_off = 0
    for (key, value) in entries:
        out += struct.pack("<H", key_off)          # key offset
        out += struct.pack("<H", 0x0402)           # data format: string
        out += struct.pack("<I", len(value) + 1)   # parameter length
        out += struct.pack("<I", len(value) + 1)   # max length
        out += struct.pack("<I", data_off)         # data offset
        key_off += len(key) + 1
        data_off += len(value) + 1
    out += keys
    out += data
    return bytes(out)


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True)
    ap.add_argument("--title-id", default="CUSA00001")
    ap.add_argument("--title", default="Test Game")
    args = ap.parse_args()
    with open(args.out, "wb") as f:
        f.write(build_sfo(args.title_id, args.title))
    print(f"wrote {args.out} ({args.title_id} / {args.title})")


if __name__ == "__main__":
    main()
