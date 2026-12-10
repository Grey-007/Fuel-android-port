#!/usr/bin/env python3
"""Read-only, bounded-memory container structure & offset scanner (Step 3A).

Uses seek() and small chunked reads ('rb') tailored for Xiaomi Pad 6
(Android ARM64, 6/8 GB shared LPDDR5, UFS 3.1) to inspect:
  - Extended archive header sectors (first 2048 bytes, second sector, tail sector)
  - Non-zero little-endian uint32 header fields and candidate file/sector offsets
  - Known compression/container magic markers via bounded streaming chunks
"""

from __future__ import annotations

import argparse
import os
from pathlib import Path
import struct
import sys

IGNORED_DIRS = {
    ".git",
    "_tools",
    "_extracted",
    "_work",
    "_output",
    "build",
    "__pycache__",
}

EXECUTABLE_EXTENSIONS = {
    ".exe",
    ".dll",
    ".so",
    ".dylib",
    ".sys",
    ".com",
    ".msi",
    ".bat",
    ".cmd",
    ".sh",
    ".o",
    ".a",
}

SECTOR_SIZE = 2048
CHUNK_SIZE = 1024 * 1024  # 1 MiB bounded streaming buffer

MAGIC_MARKERS: list[tuple[bytes, str]] = [
    (b"v1.381.67.09", "Asobo_v1.381_banner"),
    (b"\x78\x9c", "zlib_default"),
    (b"\x78\xda", "zlib_best"),
    (b"\x78\x01", "zlib_fast"),
    (b"\x1f\x8b\x08", "gzip"),
    (b"PK\x03\x04", "zip_local"),
    (b"BIK", "bink_video"),
    (b"RIFF", "riff_container"),
    (b"OggS", "ogg_stream"),
    (b"\x28\xb5\x2f\xfd", "zstd"),
    (b"\x04\x22\x4d\x18", "lz4_frame"),
]


def iter_data_files(root: Path) -> list[tuple[int, Path]]:
    """Return non-executable files sorted by descending size."""
    items: list[tuple[int, Path]] = []
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames[:] = sorted(d for d in dirnames if d not in IGNORED_DIRS)
        for fn in filenames:
            p = Path(dirpath) / fn
            if p.suffix.lower() in EXECUTABLE_EXTENSIONS:
                continue
            try:
                sz = p.lstat().st_size
            except OSError:
                continue
            items.append((sz, p))
    items.sort(key=lambda x: (-x[0], str(x[1])))
    return items


def dump_hex_nonzero_runs(buf: bytes, base_offset: int = 0, max_lines: int = 32) -> list[str]:
    """Format 16-byte lines, collapsing consecutive all-zero lines."""
    lines: list[str] = []
    zero_run = 0
    zero_start = 0
    emitted = 0

    for off in range(0, len(buf), 16):
        row = buf[off : off + 16]
        if all(b == 0 for b in row):
            if zero_run == 0:
                zero_start = base_offset + off
            zero_run += len(row)
            continue

        if zero_run > 0:
            lines.append(f"  ... ({zero_run} zero bytes from 0x{zero_start:04x}) ...")
            zero_run = 0

        if emitted >= max_lines:
            lines.append("  ... (output line limit reached) ...")
            return lines

        h_l = " ".join(f"{b:02x}" for b in row[:8])
        h_r = " ".join(f"{b:02x}" for b in row[8:])
        asc = "".join(chr(b) if 32 <= b < 127 else "." for b in row)
        lines.append(f"  {base_offset + off:04x}: {h_l:<23s}  {h_r:<23s}  |{asc}|")
        emitted += 1

    if zero_run > 0:
        lines.append(f"  ... ({zero_run} trailing zero bytes from 0x{zero_start:04x}) ...")
    return lines


def inspect_u32_table(buf: bytes, start_off: int, end_off: int) -> list[tuple[int, int]]:
    """Extract non-zero little-endian uint32 values in [start_off, end_off)."""
    entries: list[tuple[int, int]] = []
    limit = min(end_off, len(buf) - (len(buf) % 4))
    for off in range(start_off, limit, 4):
        val = struct.unpack_from("<I", buf, off)[0]
        if val != 0:
            entries.append((off, val))
    return entries


def peek_at(fh, offset: int, length: int = 64) -> bytes:
    """Seek to offset and read up to length bytes safely."""
    fh.seek(offset, os.SEEK_SET)
    return fh.read(length)


def scan_magic_window(fh, file_size: int, max_bytes: int) -> dict[str, list[int]]:
    """Stream up to max_bytes in CHUNK_SIZE blocks to sample magic markers."""
    hits: dict[str, list[int]] = {}
    max_to_scan = min(file_size, max_bytes)
    overlap = 16
    pos = 0
    tail = b""

    fh.seek(0, os.SEEK_SET)
    while pos < max_to_scan:
        to_read = min(CHUNK_SIZE, max_to_scan - pos)
        chunk = fh.read(to_read)
        if not chunk:
            break
        buf = tail + chunk
        buf_base = pos - len(tail)
        for sig, name in MAGIC_MARKERS:
            start = 0
            while True:
                idx = buf.find(sig, start)
                if idx == -1:
                    break
                abs_off = buf_base + idx
                lst = hits.setdefault(name, [])
                if len(lst) < 8 and abs_off not in lst:
                    lst.append(abs_off)
                start = idx + 1
        tail = buf[-overlap:] if len(buf) >= overlap else buf
        pos += len(chunk)
    return hits


def analyze_archive(path: Path, size: int, scan_mb: int) -> None:
    """Perform bounded read-only structural scan of a single file."""
    print(f"============================================================")
    print(f"FILE: {path}")
    print(f"Size: {size:,} bytes ({size / (1024 * 1024):.2f} MiB) | mod 2048 = {size % SECTOR_SIZE}")

    with open(path, "rb") as fh:
        sector0 = peek_at(fh, 0, SECTOR_SIZE)
        print("\n[Sector 0: 0x0000..0x07FF (non-zero runs)]")
        for line in dump_hex_nonzero_runs(sector0, base_offset=0, max_lines=32):
            print(line)

        u32_fields = inspect_u32_table(sector0, 0x40, min(0x200, len(sector0)))
        if u32_fields:
            print("\n[Non-zero LE uint32 values in 0x0040..0x01FF]")
            for off, val in u32_fields[:24]:
                notes: list[str] = []
                if val % SECTOR_SIZE == 0 and val > 0:
                    notes.append(f"sector*{val // SECTOR_SIZE}")
                if SECTOR_SIZE <= val < size:
                    notes.append("valid_byte_off")
                if 1 <= val < (size // SECTOR_SIZE):
                    notes.append(f"as_sector->0x{val * SECTOR_SIZE:x}")
                note_str = f"  ({', '.join(notes)})" if notes else ""
                print(f"  0x{off:04x}: {val:10d} (0x{val:08x}){note_str}")

        if size >= SECTOR_SIZE * 2:
            sec1 = peek_at(fh, SECTOR_SIZE, 128)
            print("\n[Sector 1 Start: 0x0800..0x087F]")
            for line in dump_hex_nonzero_runs(sec1, base_offset=SECTOR_SIZE, max_lines=10):
                print(line)

        if size >= SECTOR_SIZE * 2:
            tail_off = max(0, size - SECTOR_SIZE)
            tail = peek_at(fh, tail_off, 128)
            print(f"\n[Last Sector Start: 0x{tail_off:08x}]")
            for line in dump_hex_nonzero_runs(tail, base_offset=tail_off, max_lines=10):
                print(line)

        if scan_mb > 0:
            hits = scan_magic_window(fh, size, scan_mb * 1024 * 1024)
            print(f"\n[Magic Marker Scan: first {min(size, scan_mb * 1024 * 1024) / (1024 * 1024):.2f} MiB]")
            if not hits:
                print("  No known magic markers matched in scanned window.")
            else:
                for name, offs in sorted(hits.items()):
                    off_str = ", ".join(f"0x{o:x}" for o in offs)
                    print(f"  {name:20s}: sample offsets [{off_str}]")
    print()


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Read-only bounded-memory container structure scanner (Step 3A)."
    )
    parser.add_argument("--root", type=Path, default=Path("."), help="Workspace root.")
    parser.add_argument("--top", type=int, default=3, help="Top N largest files (default: 3).")
    parser.add_argument(
        "--scan-mb",
        type=int,
        default=8,
        help="Max MiB per file to stream-scan for magic bytes (default: 8, 0 disables).",
    )
    parser.add_argument(
        "files",
        nargs="*",
        type=Path,
        help="Optional explicit file paths to inspect instead of --top.",
    )
    args = parser.parse_args(argv)

    targets: list[tuple[int, Path]] = []
    if args.files:
        for fp in args.files:
            if fp.is_file():
                targets.append((fp.lstat().st_size, fp))
            else:
                print(f"Skipping missing file: {fp}", file=sys.stderr)
    else:
        targets = iter_data_files(args.root)[: args.top]

    if not targets:
        print("No target files found.", file=sys.stderr)
        return 1

    for size, path in targets:
        analyze_archive(path, size, args.scan_mb)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
