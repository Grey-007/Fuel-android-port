#!/usr/bin/env python3
"""Bounded read-only sample extractor for FUEL (2009) .DPC archives (Step 3B).

Hardware safety constraints (Xiaomi Pad 6 / Android ARM64):
  - Opens source archives strictly read-only ('rb').
  - Never loads whole multi-hundred-MB archives into RAM; uses seek() + bounded
    chunked reads (<= 64 KiB streaming copy buffer).
  - Verifies Sector 0 header bounds against actual file size before seeking.
  - Enforces strict caps on extracted entry count (--max-entries, default 3)
    and per-item byte size (--max-bytes, default 1 MiB) into _extracted_samples/.
"""

from __future__ import annotations

import argparse
from dataclasses import dataclass
import os
from pathlib import Path
import struct
import sys

SECTOR_SIZE = 2048
COPY_CHUNK = 65536
HARD_MAX_BYTES = 1024 * 1024  # 1 MiB strict ceiling per extracted item
DEFAULT_OUT_DIR = Path("_extracted_samples")


@dataclass(frozen=True)
class DpcBlockRecord:
    index: int
    object_count: int
    aligned_size: int
    raw_size: int
    extra_size: int
    first_obj_crc: int
    reserved: int


@dataclass(frozen=True)
class DpcObjectEntry:
    index: int
    offset: int
    data_size: int
    link_size: int
    decomp_size: int
    comp_size: int
    class_crc: int
    object_crc: int

    @property
    def total_record_bytes(self) -> int:
        return 24 + self.data_size

    @property
    def payload_offset(self) -> int:
        return self.offset + 24 + self.link_size

    @property
    def payload_size(self) -> int:
        return max(0, self.data_size - self.link_size)

    @property
    def is_compressed(self) -> bool:
        return self.comp_size != 0


def parse_sector0(fh, file_size: int) -> tuple[str, list[DpcBlockRecord]]:
    """Read and validate Sector 0 (first 2048 bytes) of a .DPC archive."""
    fh.seek(0, os.SEEK_SET)
    sec0 = fh.read(SECTOR_SIZE)
    if len(sec0) < SECTOR_SIZE:
        raise ValueError(f"File too small for Sector 0 header ({len(sec0)} bytes)")

    banner = sec0[:0x40].split(b"\x00", 1)[0].decode("ascii", errors="replace")
    declared_size = struct.unpack_from("<I", sec0, 0x073C)[0]
    if declared_size != file_size:
        raise ValueError(
            f"Header size mismatch: 0x073C declares {declared_size}, actual size {file_size}"
        )

    rec_count = struct.unpack_from("<I", sec0, 0x0104)[0]
    if rec_count == 0 or 0x0120 + rec_count * 24 > 0x0720:
        raise ValueError(f"Implausible block record count: {rec_count}")

    records: list[DpcBlockRecord] = []
    for i in range(rec_count):
        f0, f1, f2, f3, f4, f5 = struct.unpack_from("<6I", sec0, 0x0120 + i * 24)
        if f1 > file_size:
            raise ValueError(f"Block {i} aligned_size {f1} exceeds file_size {file_size}")
        records.append(
            DpcBlockRecord(
                index=i,
                object_count=f0,
                aligned_size=f1,
                raw_size=f2,
                extra_size=f3,
                first_obj_crc=f4,
                reserved=f5,
            )
        )
    return banner, records


def walk_block_entries(
    fh,
    file_size: int,
    block_offset: int,
    block_raw_size: int,
    max_scan_entries: int,
) -> list[DpcObjectEntry]:
    """Stream-walk object headers in a block without reading payloads into RAM."""
    entries: list[DpcObjectEntry] = []
    block_end = block_offset + block_raw_size
    if block_end > file_size:
        raise ValueError(f"Block end 0x{block_end:x} exceeds file size 0x{file_size:x}")

    pos = block_offset
    idx = 0
    while pos + 24 <= block_end and idx < max_scan_entries:
        fh.seek(pos, os.SEEK_SET)
        hdr = fh.read(24)
        if len(hdr) < 24:
            break
        data_size, link_size, decomp_size, comp_size, class_crc, obj_crc = struct.unpack(
            "<6I", hdr
        )
        if data_size == 0 and class_crc == 0 and obj_crc == 0:
            break
        if link_size > data_size or pos + 24 + data_size > block_end:
            raise ValueError(
                f"Corrupt/out-of-bounds object header at 0x{pos:x}: "
                f"data_size=0x{data_size:x}, link_size=0x{link_size:x}, block_end=0x{block_end:x}"
            )
        entries.append(
            DpcObjectEntry(
                index=idx,
                offset=pos,
                data_size=data_size,
                link_size=link_size,
                decomp_size=decomp_size,
                comp_size=comp_size,
                class_crc=class_crc,
                object_crc=obj_crc,
            )
        )
        pos += 24 + data_size
        idx += 1
    return entries


def safe_out_path(out_dir: Path, archive_stem: str, filename: str) -> Path:
    """Resolve a sanitized output path strictly inside out_dir/archive_stem."""
    clean_stem = "".join(c if c.isalnum() or c in "-_" else "_" for c in archive_stem)
    clean_name = Path(filename).name
    target_dir = (out_dir / clean_stem).resolve()
    out_root = out_dir.resolve()
    if out_root not in target_dir.parents and target_dir != out_root:
        raise ValueError(f"Unsafe output directory: {target_dir}")
    target_dir.mkdir(parents=True, exist_ok=True)
    return target_dir / clean_name


def stream_copy_slice(
    fh, src_offset: int, length: int, dst_path: Path, file_size: int
) -> int:
    """Copy a bounded byte slice from read-only fh to dst_path."""
    if src_offset < 0 or length < 0 or src_offset + length > file_size:
        raise ValueError(
            f"Slice [0x{src_offset:x}, 0x{src_offset + length:x}) out of bounds (size=0x{file_size:x})"
        )
    fh.seek(src_offset, os.SEEK_SET)
    remaining = length
    written = 0
    with open(dst_path, "wb") as out_fh:
        while remaining > 0:
            chunk = fh.read(min(COPY_CHUNK, remaining))
            if not chunk:
                break
            out_fh.write(chunk)
            written += len(chunk)
            remaining -= len(chunk)
    return written


def preview_hex_ascii(path: Path, limit: int = 64) -> str:
    """Read up to limit bytes from an extracted sample for summary display."""
    with open(path, "rb") as fh:
        buf = fh.read(limit)
    lines: list[str] = []
    for off in range(0, len(buf), 16):
        row = buf[off : off + 16]
        hl = " ".join(f"{b:02x}" for b in row[:8])
        hr = " ".join(f"{b:02x}" for b in row[8:])
        asc = "".join(chr(b) if 32 <= b < 127 else "." for b in row)
        lines.append(f"    {off:04x}: {hl:<23s}  {hr:<23s}  |{asc}|")
    return "\n".join(lines)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Bounded read-only sample extractor for FUEL .DPC archives (Step 3B)."
    )
    parser.add_argument(
        "archive",
        type=Path,
        help="Path to source .DPC archive (opened strictly read-only).",
    )
    parser.add_argument(
        "--out-dir",
        type=Path,
        default=DEFAULT_OUT_DIR,
        help="Output directory (default: _extracted_samples).",
    )
    parser.add_argument(
        "--max-entries",
        type=int,
        default=3,
        help="Maximum number of entries to extract (default: 3).",
    )
    parser.add_argument(
        "--max-bytes",
        type=int,
        default=HARD_MAX_BYTES,
        help="Maximum byte size per extracted item (capped at 1 MiB).",
    )
    parser.add_argument(
        "--scan-limit",
        type=int,
        default=64,
        help="Maximum Block 0 headers to walk when selecting samples (default: 64).",
    )
    args = parser.parse_args(argv)

    if args.max_bytes <= 0 or args.max_bytes > HARD_MAX_BYTES:
        print(
            f"Error: --max-bytes must be between 1 and {HARD_MAX_BYTES} (1 MiB).",
            file=sys.stderr,
        )
        return 2
    if not args.archive.is_file():
        print(f"Error: archive not found: {args.archive}", file=sys.stderr)
        return 1

    file_size = args.archive.lstat().st_size
    with open(args.archive, "rb") as fh:
        banner, records = parse_sector0(fh, file_size)
        print(f"Archive: {args.archive} ({file_size:,} bytes)")
        print(f"Banner : {banner}")
        print(f"Blocks : {len(records)}")
        for rec in records:
            print(
                f"  Block[{rec.index}]: objs={rec.object_count}, aligned=0x{rec.aligned_size:x}, "
                f"raw=0x{rec.raw_size:x}, extra=0x{rec.extra_size:x}, first_crc=0x{rec.first_obj_crc:08x}"
            )

        block0 = records[0]
        entries = walk_block_entries(
            fh,
            file_size=file_size,
            block_offset=SECTOR_SIZE,
            block_raw_size=block0.raw_size,
            max_scan_entries=args.scan_limit,
        )
        print(f"\nWalked {len(entries)} Block 0 object headers (capped at scan-limit={args.scan_limit}).")

        selected = [e for e in entries if 0 < e.total_record_bytes <= args.max_bytes][: args.max_entries]
        if not selected:
            print("No entries fit within the --max-bytes cap.", file=sys.stderr)
            return 1

        sec0_out = safe_out_path(args.out_dir, args.archive.stem, "sector0_header.bin")
        sec0_written = stream_copy_slice(fh, 0, min(SECTOR_SIZE, args.max_bytes), sec0_out, file_size)
        print(f"\nExtracted Sector 0 header -> {sec0_out} ({sec0_written} bytes)")

        print(f"Extracting {len(selected)} small sample entries (cap <= {args.max_bytes:,} B each):")
        for entry in selected:
            tag = "comp" if entry.is_compressed else "raw"
            fname = f"entry_{entry.index:03d}_cls_{entry.class_crc:08x}_obj_{entry.object_crc:08x}_{tag}.bin"
            dst = safe_out_path(args.out_dir, args.archive.stem, fname)
            written = stream_copy_slice(
                fh, entry.offset, entry.total_record_bytes, dst, file_size
            )
            print(
                f"\n  [Entry {entry.index}] -> {dst} ({written} bytes)\n"
                f"    offset=0x{entry.offset:x}, data_size=0x{entry.data_size:x}, "
                f"link_size=0x{entry.link_size:x}, decomp_size=0x{entry.decomp_size:x}, "
                f"comp_size=0x{entry.comp_size:x} ({'COMPRESSED' if entry.is_compressed else 'UNCOMPRESSED'})\n"
                f"    class_crc=0x{entry.class_crc:08x}, object_crc=0x{entry.object_crc:08x}"
            )
            print(preview_hex_ascii(dst, limit=64))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
