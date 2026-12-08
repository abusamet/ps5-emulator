#!/usr/bin/env python3
"""Generate a synthetic PS5-style ELF64 for testing ps5emu.

The file is a minimal ET_SCE_DYNEXEC (eboot with ASLR) containing one
PT_LOAD segment with a tiny program:
    mov rax, 0x1234        ; 48 C7 C0 34 12 00 00
    add rax, 0x10          ; 48 83 C0 10
    ret                    ; C3
It is NOT a real game file — it is built from scratch so the ELF parser,
module loader and CPU interpreter can be exercised without any Sony
code or firmware. Optionally wraps the ELF in a SELF container
(--self) using the PS5 magic 0xEEF51454.
"""
import argparse
import struct

ET_SCE_DYNEXEC = 0xFE10
PT_LOAD = 1
PF_R = 4
PF_W = 2
PF_X = 1

CODE = bytes([
    0x48, 0xB8, 0x34, 0x12, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,  # mov rax, 0x1234
    0x48, 0x83, 0xC0, 0x10,                    # add rax, 0x10
    0xC3,                                      # ret
])

VADDR = 0x1000


def build_elf() -> bytes:
    ehsize = 64
    phentsize = 56
    phnum = 1
    phoff = ehsize
    code_off = phoff + phentsize * phnum
    entry = VADDR
    eh = struct.pack(
        "<16sHHIQQQIHHHHHH",
        b"\x7fELF" + bytes([2, 1, 1, 9]) + bytes(8),  # e_ident (class 64, LE, FreeBSD ABI)
        ET_SCE_DYNEXEC, 62, 1, entry, phoff, 0, 0,
        ehsize, phentsize, phnum, 0, 0, 0,
    )
    ph = struct.pack(
        "<IIQQQQQQ",
        PT_LOAD, PF_R | PF_X, code_off, VADDR, VADDR, len(CODE), len(CODE), 0x1000,
    )
    return eh + ph + CODE


def build_self(elf: bytes) -> bytes:
    # SELF header (0x20) + one entry (0x20) + ELF. The entry describes
    # the ELF payload as an ordered, unencrypted segment.
    header_size = 0x40
    num_entries = 1
    header = struct.pack(
        "<I4B I H H Q H H I",
        0xEEF51454, 1, 0, 1, 0, 0, header_size, 0, len(elf) + header_size,
        num_entries, 0, 0,  # trailing u32 is reserved (header is 0x20 bytes)
    )
    assert len(header) == 0x20
    entry = struct.pack("<QQQQ", 0x1, header_size, len(elf), len(elf))
    return header + entry + elf


def main():
    ap = argparse.ArgumentParser(description="Generate a synthetic PS5 test ELF")
    ap.add_argument("--out", required=True, help="output path")
    ap.add_argument("--self", action="store_true", help="wrap the ELF in a SELF container")
    args = ap.parse_args()
    data = build_elf()
    if args.self:
        data = build_self(data)
    with open(args.out, "wb") as f:
        f.write(data)
    print(f"wrote {len(data)} bytes to {args.out}")


if __name__ == "__main__":
    main()
