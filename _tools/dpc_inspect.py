#!/usr/bin/env python3
"""Read-only multi-block .DPC archive & class_crc cataloger (Step 3D).

Hardware safety constraints (Xiaomi Pad 6 / Android ARM64):
  - Opens source .DPC archives strictly read-only ('rb').
  - Walks each block sequentially via bounded chunked reads rather than
    loading entire multi-hundred-MB archives into LPDDR5 RAM.
  - Verifies Sector 0 bounds, multi-block CRC anchors, and Asobo LZSS payloads,
    and catalogs class_crc asset types + streaming pool headers.
"""

from __future__ import annotations

import argparse
import collections
from dataclasses import dataclass
import os
from pathlib import Path
import struct
import sys

SCRIPT_DIR = Path(__file__).resolve().parent
if str(SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPT_DIR))

from asobo_lzss import decompress_object_payload  # noqa: E402

SECTOR_SIZE = 2048


@dataclass(frozen=True)
class BlockInfo:
    index: int
    offset: int
    object_count: int
    aligned_size: int
    raw_size: int
    extra_size: int
    first_crc: int


@dataclass
class ClassStats:
    count: int = 0
    comp_count: int = 0
    link_bytes: int = 0
    raw_payload_bytes: int = 0
    decomp_bytes: int = 0
    sample_hint: str = ""


def classify_payload_hint(payload: bytes) -> str:
    """Detect readable magic or text markers in a small decoded sample."""
    if not payload:
        return "empty"
    if payload.startswith(b"DDS "):
        return "DDS_texture"
    if payload.startswith(b"RIFF"):
        return "RIFF_audio"
    # Length-prefixed ASCII script/link snippet (uint32 len + printable ASCII)
    if len(payload) >= 8:
        slen = struct.unpack_from("<I", payload, 0)[0]
        if 3 <= slen <= len(payload) - 4:
            sub = payload[4 : 4 + min(slen, 48)]
            if all(b in (9, 10, 13) or 32 <= b < 127 for b in sub):
                txt = sub.decode("ascii", errors="replace").replace("\n", "\\n").replace("\r", "")
                return f"str:{txt[:36]!r}"
    if all(b in (9, 10, 13) or 32 <= b < 127 for b in payload[: min(len(payload), 16)]):
        txt = payload[:32].decode("ascii", errors="replace").replace("\n", "\\n").replace("\r", "")
        return f"ascii:{txt!r}"
    return f"bin:{payload[:8].hex()}"


def inspect_dpc(path: Path, verify_lzss: bool, top_classes: int) -> bool:
    """Inspect all blocks of a .DPC archive and print a concise catalog."""
    file_size = path.lstat().st_size
    all_ok = True

    with open(path, "rb") as fh:
        sec0 = fh.read(SECTOR_SIZE)
        if len(sec0) < SECTOR_SIZE:
            raise ValueError(f"{path}: truncated Sector 0")

        banner = sec0[:0x40].split(b"\x00", 1)[0].decode("ascii", errors="replace")
        ver, block_count = struct.unpack_from("<II", sec0, 0x100)
        x108, x10c, x110 = struct.unpack_from("<III", sec0, 0x108)
        consts = struct.unpack_from("<III", sec0, 0x114)
        decl_size = struct.unpack_from("<I", sec0, 0x73C)[0]
        bpath = sec0[0x740:0x7C0].split(b"\x00", 1)[0].decode("ascii", errors="replace")

        blocks: list[BlockInfo] = []
        cursor = SECTOR_SIZE
        for i in range(block_count):
            objs, aln, raw, extra, crc, res = struct.unpack_from("<6I", sec0, 0x120 + i * 24)
            blocks.append(BlockInfo(i, cursor, objs, aln, raw, extra, crc))
            cursor += aln

        print(f"============================================================")
        print(f"ARCHIVE: {path}")
        print(
            f"Size: {file_size:,} B (0x{file_size:x}) | 0x73C={decl_size:,} "
            f"({'MATCH' if decl_size == file_size else 'MISMATCH'})"
        )
        print(f"Banner: {banner!r} | ver={ver} | consts={consts} | blocks={block_count}")
        print(f"BuildPath: {bpath!r}")
        print(f"BlocksEnd: 0x{cursor:x} (expected 0x800+0x110=0x{SECTOR_SIZE + x110:x})")

        class_map: dict[int, ClassStats] = collections.defaultdict(ClassStats)
        total_walked = 0
        total_comp = 0
        lzss_ok = 0
        lzss_fail = 0

        for blk in blocks:
            blk_end = blk.offset + blk.raw_size
            if blk_end > file_size:
                print(f"  [ERROR] Block[{blk.index}] end 0x{blk_end:x} > file_size")
                all_ok = False
                continue

            fh.seek(blk.offset, os.SEEK_SET)
            hdr0 = fh.read(24)
            first_obj_crc = struct.unpack_from("<I", hdr0, 20)[0] if len(hdr0) == 24 else 0
            crc_match = first_obj_crc == blk.first_crc
            if not crc_match:
                all_ok = False

            pos = blk.offset
            walked = 0
            while pos + 24 <= blk_end:
                fh.seek(pos, os.SEEK_SET)
                ds, ls, dec, comp, cls_crc, obj_crc = struct.unpack("<6I", fh.read(24))
                if ds == 0 and cls_crc == 0 and obj_crc == 0:
                    break
                if ls > ds or pos + 24 + ds > blk_end:
                    print(f"  [ERROR] Corrupt object at 0x{pos:x} in Block[{blk.index}]")
                    all_ok = False
                    break

                st = class_map[cls_crc]
                st.count += 1
                st.link_bytes += ls
                body_len = ds - ls
                st.raw_payload_bytes += body_len
                if comp > 0:
                    st.comp_count += 1
                    total_comp += 1
                    st.decomp_bytes += dec
                else:
                    st.decomp_bytes += dec

                if verify_lzss and comp > 0:
                    fh.seek(pos + 24 + ls, os.SEEK_SET)
                    payload = fh.read(body_len)
                    try:
                        decoded = decompress_object_payload(payload)
                        if len(decoded) != dec:
                            raise ValueError(f"len {len(decoded)} != {dec}")
                        lzss_ok += 1
                        if not st.sample_hint:
                            st.sample_hint = classify_payload_hint(decoded[:64])
                    except Exception as exc:
                        lzss_fail += 1
                        all_ok = False
                        if lzss_fail <= 3:
                            print(
                                f"  [LZSS FAIL] Block[{blk.index}] obj#{walked} "
                                f"@ 0x{pos:x} cls=0x{cls_crc:08x}: {exc}"
                            )
                elif not st.sample_hint:
                    fh.seek(pos + 24 + ls, os.SEEK_SET)
                    sample = fh.read(min(64, body_len))
                    if not sample and ls > 0:
                        fh.seek(pos + 24, os.SEEK_SET)
                        sample = fh.read(min(64, ls))
                    st.sample_hint = classify_payload_hint(sample)

                pos += 24 + ds
                walked += 1

            total_walked += walked
            print(
                f"  Block[{blk.index}] @ 0x{blk.offset:07x}: walked={walked}/{blk.object_count} "
                f"raw=0x{blk.raw_size:x} aligned=0x{blk.aligned_size:x} "
                f"first_crc={'OK' if crc_match else 'FAIL'}"
            )

        if cursor < file_size:
            fh.seek(cursor, os.SEEK_SET)
            pool_hdr = fh.read(16)
            if len(pool_hdr) == 16:
                buf_sz, sec_sz, n_a, n_b = struct.unpack("<4I", pool_hdr)
                rem = file_size - cursor
                print(
                    f"  StreamingPool @ 0x{cursor:07x} ({rem:,} B / {rem / (1024*1024):.2f} MiB): "
                    f"buf=0x{buf_sz:x}, sec=0x{sec_sz:x}, n_a={n_a}, n_b={n_b}"
                )

        if verify_lzss:
            print(
                f"  LZSS Verification: {lzss_ok}/{total_comp} exact "
                f"(failures={lzss_fail})"
            )

        print(f"  Class Catalog ({len(class_map)} distinct class_crc types across {total_walked} objects):")
        sorted_cls = sorted(
            class_map.items(),
            key=lambda kv: (-kv[1].decomp_bytes - kv[1].link_bytes, -kv[1].count),
        )
        for cls_crc, st in sorted_cls[:top_classes]:
            print(
                f"    0x{cls_crc:08x}: count={st.count:5d} (comp={st.comp_count:5d}) "
                f"link={st.link_bytes:9,d}B raw_body={st.raw_payload_bytes:9,d}B "
                f"dec={st.decomp_bytes:10,d}B | {st.sample_hint}"
            )
    print()
    return all_ok


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Read-only multi-block .DPC inspector & class_crc cataloger."
    )
    parser.add_argument("archives", nargs="+", type=Path, help=".DPC archive paths.")
    parser.add_argument(
        "--verify-lzss",
        action="store_true",
        help="Decompress and verify every LZSS-compressed object across all blocks.",
    )
    parser.add_argument(
        "--top-classes",
        type=int,
        default=12,
        help="Max class_crc rows to display per archive (default: 12).",
    )
    args = parser.parse_args(argv)

    overall_ok = True
    for arch in args.archives:
        if not arch.is_file():
            print(f"Missing archive: {arch}", file=sys.stderr)
            overall_ok = False
            continue
        if not inspect_dpc(arch, verify_lzss=args.verify_lzss, top_classes=args.top_classes):
            overall_ok = False
    return 0 if overall_ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
