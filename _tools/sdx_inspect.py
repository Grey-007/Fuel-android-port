#!/usr/bin/env python3
"""Read-only .sdx audio bank TOC inspector for FUEL (2009) (Step 3D).

Opens MUSIC/DIALOG/*.sdx strictly read-only ('rb'), validates the 16-byte bank
header and 16-byte TOC entries against file size, and samples the first chunk's
encoding/header bytes without loading full files into memory.
"""

from __future__ import annotations

import argparse
import os
from pathlib import Path
import struct
import sys


def inspect_sdx(path: Path, sample_entries: int = 5) -> bool:
    """Validate TOC bounds and summarize a .sdx audio container."""
    file_size = path.lstat().st_size
    with open(path, "rb") as fh:
        hdr = fh.read(16)
        if len(hdr) < 16:
            print(f"{path}: truncated header", file=sys.stderr)
            return False
        magic, count, pad0, pad1 = struct.unpack("<4I", hdr)
        toc_bytes = count * 16
        if 16 + toc_bytes > file_size:
            print(f"{path}: TOC size {16 + toc_bytes} > file_size {file_size}", file=sys.stderr)
            return False

        entries: list[tuple[int, int, int, int]] = []
        oob = 0
        total_payload = 0
        flags_set: set[int] = set()
        aligned_2048 = 0

        for _ in range(count):
            rec = fh.read(16)
            cid, flags, offset, size = struct.unpack("<4I", rec)
            entries.append((cid, flags, offset, size))
            flags_set.add(flags)
            total_payload += size
            if offset % 2048 == 0:
                aligned_2048 += 1
            if offset + size > file_size:
                oob += 1

        print(f"=== {path} ({file_size:,} B) ===")
        print(
            f"  Header : magic=0x{magic:04x} ({magic}) | count={count} | "
            f"pad=({pad0},{pad1}) | TOC_end=0x{16 + toc_bytes:x}"
        )
        print(
            f"  Checks : oob={oob} | 2048B-aligned={aligned_2048}/{count} | "
            f"flags={[hex(f) for f in sorted(flags_set)]} | total_payload={total_payload:,} B"
        )
        for idx, (cid, flags, offset, size) in enumerate(entries[:sample_entries]):
            fh.seek(offset, os.SEEK_SET)
            head = fh.read(min(24, size))
            print(
                f"  [{idx:03d}] id=0x{cid:08x} flags=0x{flags:08x} off=0x{offset:07x} "
                f"size={size:7,d}B | head={head[:16].hex(' ')}"
            )
    print()
    return oob == 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Read-only .sdx audio bank inspector.")
    parser.add_argument(
        "files",
        nargs="*",
        type=Path,
        default=sorted(Path("MUSIC/DIALOG").glob("*.sdx")),
        help="Target .sdx files (default: MUSIC/DIALOG/*.sdx).",
    )
    args = parser.parse_args(argv)
    if not args.files:
        print("No .sdx files found.", file=sys.stderr)
        return 1
    ok = True
    for p in args.files:
        if not p.is_file() or not inspect_sdx(p):
            ok = False
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
