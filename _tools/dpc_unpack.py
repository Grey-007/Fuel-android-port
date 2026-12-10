#!/usr/bin/env python3
"""Safe, bounded-memory, read-only selective .DPC unpacker (Step 3E).

Hardware safety constraints (Xiaomi Pad 6 / Android ARM64):
  - Opens source .DPC archives strictly read-only ('rb').
  - Never loads whole archives into LPDDR5 RAM; seeks directly to verified
    block/object/sector offsets and enforces per-item and total byte caps.
  - Writes extracted outputs strictly inside _extracted/<archive_stem>/ with
    path-traversal sanitization.
  - Automatically decompresses Asobo Adaptive 30-Bit LZSS payloads.
"""

from __future__ import annotations

import argparse
import os
from pathlib import Path
import struct
import sys

SCRIPT_DIR = Path(__file__).resolve().parent
if str(SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPT_DIR))

from asobo_lzss import decompress_object_payload  # noqa: E402

SECTOR_SIZE = 2048
DEFAULT_OUT_DIR = Path("_extracted")


def sanitize_out_path(out_root: Path, archive_stem: str, filename: str) -> Path:
    """Resolve an output file strictly beneath out_root/archive_stem."""
    clean_stem = "".join(c if c.isalnum() or c in "-_" else "_" for c in archive_stem)
    clean_name = Path(filename).name
    if not clean_name or clean_name in (".", ".."):
        raise ValueError(f"Unsafe output filename: {filename!r}")
    root_resolved = out_root.resolve()
    target_dir = (root_resolved / clean_stem).resolve()
    if root_resolved not in target_dir.parents and target_dir != root_resolved:
        raise ValueError(f"Unsafe target directory: {target_dir}")
    target_dir.mkdir(parents=True, exist_ok=True)
    return target_dir / clean_name


def parse_blocks(fh, file_size: int) -> list[tuple[int, int, int, int, int]]:
    """Return list of (block_idx, offset, obj_count, raw_size, aligned_size)."""
    fh.seek(0, os.SEEK_SET)
    sec0 = fh.read(SECTOR_SIZE)
    if len(sec0) < SECTOR_SIZE:
        raise ValueError("Truncated Sector 0 header")
    decl_size = struct.unpack_from("<I", sec0, 0x73C)[0]
    if decl_size != file_size:
        raise ValueError(f"Sector 0 size 0x{decl_size:x} != actual 0x{file_size:x}")
    n_blocks = struct.unpack_from("<I", sec0, 0x104)[0]
    blocks = []
    cursor = SECTOR_SIZE
    for i in range(n_blocks):
        objs, aln, raw, _, _, _ = struct.unpack_from("<6I", sec0, 0x120 + i * 24)
        if cursor + raw > file_size:
            raise ValueError(f"Block[{i}] exceeds archive EOF")
        blocks.append((i, cursor, objs, raw, aln))
        cursor += aln
    return blocks


def detect_extension(cls_crc: int, link: bytes, body: bytes) -> str:
    """Choose a helpful file extension for unpacked objects."""
    if cls_crc == 0x57B1F99E and len(body) > 0:
        return ".dxt_tex.bin"
    if body.startswith(b"DDS "):
        return ".dds"
    if len(body) >= 8:
        slen = struct.unpack_from("<I", body, 0)[0]
        if 3 <= slen <= len(body) - 4 and all(
            b in (9, 10, 13) or 32 <= b < 127 for b in body[4 : 4 + min(slen, 32)]
        ):
            return ".txt"
    return ".bin"


def run_unpack(args: argparse.Namespace) -> int:
    archive: Path = args.archive
    if not archive.is_file():
        print(f"Archive not found: {archive}", file=sys.stderr)
        return 1

    file_size = archive.lstat().st_size
    max_item_bytes = args.max_item_mb * 1024 * 1024
    max_total_bytes = args.max_total_mb * 1024 * 1024
    cls_filter = int(args.class_crc, 16) if args.class_crc else None
    obj_filter = int(args.object_crc, 16) if args.object_crc else None

    with open(archive, "rb") as fh:
        if args.pool_sector is not None:
            sec_off = args.pool_sector * SECTOR_SIZE
            if sec_off + 24 > file_size:
                print(f"Pool sector 0x{args.pool_sector:x} out of bounds", file=sys.stderr)
                return 1
            fh.seek(sec_off, os.SEEK_SET)
            ds, ls, dec, comp, cls_crc, obj_crc = struct.unpack("<6I", fh.read(24))
            if sec_off + 24 + ds > file_size:
                print("Pool object exceeds EOF", file=sys.stderr)
                return 1
            if dec > max_item_bytes:
                print(f"Pool object size {dec} exceeds --max-item-mb cap", file=sys.stderr)
                return 1
            link = fh.read(ls)
            raw_body = fh.read(ds - ls)
            body = decompress_object_payload(raw_body) if comp > 0 else raw_body
            ext = detect_extension(cls_crc, link, body)
            out_path = sanitize_out_path(
                args.out_dir,
                archive.stem,
                f"pool_sec_{args.pool_sector:05x}_cls_{cls_crc:08x}_obj_{obj_crc:08x}{ext}",
            )
            out_path.write_bytes(body)
            print(
                f"Extracted pool sector 0x{args.pool_sector:x} (cls=0x{cls_crc:08x}, "
                f"obj=0x{obj_crc:08x}, {len(body):,} B) -> {out_path}"
            )
            return 0

        blocks = parse_blocks(fh, file_size)
        extracted = 0
        total_written = 0
        matched = 0

        for blk_idx, blk_off, _, blk_raw, _ in blocks:
            if args.block is not None and blk_idx != args.block:
                continue
            pos = blk_off
            blk_end = blk_off + blk_raw
            idx = 0
            while pos + 24 <= blk_end:
                fh.seek(pos, os.SEEK_SET)
                ds, ls, dec, comp, cls_crc, obj_crc = struct.unpack("<6I", fh.read(24))
                if ds == 0 and cls_crc == 0 and obj_crc == 0:
                    break
                next_pos = pos + 24 + ds

                matches = True
                if cls_filter is not None and cls_crc != cls_filter:
                    matches = False
                if obj_filter is not None and obj_crc != obj_filter:
                    matches = False

                if matches:
                    matched += 1
                    if args.list:
                        if matched <= args.max_items:
                            print(
                                f"blk={blk_idx} idx={idx:5d} off=0x{pos:08x} "
                                f"cls=0x{cls_crc:08x} obj=0x{obj_crc:08x} "
                                f"link={ls:4d}B comp={comp:7d}B dec={dec:7d}B"
                            )
                    else:
                        out_est = dec if comp > 0 else (ds - ls)
                        if out_est > max_item_bytes:
                            print(
                                f"  [SKIP] obj 0x{obj_crc:08x} ({out_est:,} B) > --max-item-mb",
                                file=sys.stderr,
                            )
                        elif total_written + out_est > max_total_bytes:
                            print("Reached --max-total-mb cap; stopping safely.")
                            return 0
                        else:
                            link = fh.read(ls)
                            raw_body = fh.read(ds - ls)
                            body = decompress_object_payload(raw_body) if comp > 0 else raw_body
                            ext = detect_extension(cls_crc, link, body)
                            fname = (
                                f"b{blk_idx}_i{idx:05d}_cls_{cls_crc:08x}_obj_{obj_crc:08x}{ext}"
                            )
                            out_path = sanitize_out_path(args.out_dir, archive.stem, fname)
                            out_path.write_bytes(body)
                            if link:
                                link_path = sanitize_out_path(
                                    args.out_dir,
                                    archive.stem,
                                    f"b{blk_idx}_i{idx:05d}_cls_{cls_crc:08x}_obj_{obj_crc:08x}.link.bin",
                                )
                                link_path.write_bytes(link)
                            extracted += 1
                            total_written += len(body) + len(link)
                            print(
                                f"  [{extracted}] blk={blk_idx} idx={idx} cls=0x{cls_crc:08x} "
                                f"obj=0x{obj_crc:08x} body={len(body):,}B -> {out_path}"
                            )
                            if extracted >= args.max_items:
                                return 0
                pos = next_pos
                idx += 1

        if args.list:
            print(f"Listed {min(matched, args.max_items)}/{matched} matching entries.")
        else:
            print(f"Done: extracted {extracted} items ({total_written:,} B total).")
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Safe bounded-memory selective .DPC unpacker (Step 3E)."
    )
    parser.add_argument("archive", type=Path, help="Source .DPC archive (read-only).")
    parser.add_argument("--out-dir", type=Path, default=DEFAULT_OUT_DIR, help="Output root.")
    parser.add_argument("--list", action="store_true", help="List entries without writing files.")
    parser.add_argument("--block", type=int, default=None, help="Filter by block index.")
    parser.add_argument("--class-crc", type=str, default=None, help="Hex class_crc filter.")
    parser.add_argument("--object-crc", type=str, default=None, help="Hex object_crc filter.")
    parser.add_argument(
        "--pool-sector",
        type=lambda s: int(s, 0),
        default=None,
        help="Extract a StreamingPool object starting at sector index (decimal or 0x hex).",
    )
    parser.add_argument("--max-items", type=int, default=10, help="Max items (default: 10).")
    parser.add_argument("--max-item-mb", type=int, default=4, help="Max MiB per item (default: 4).")
    parser.add_argument("--max-total-mb", type=int, default=16, help="Max total MiB (default: 16).")
    return run_unpack(parser.parse_args(argv))


if __name__ == "__main__":
    raise SystemExit(main())
