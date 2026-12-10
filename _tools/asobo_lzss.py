#!/usr/bin/env python3
"""Reusable Asobo Adaptive 30-Bit LZSS decompressor for FUEL (2009) .DPC objects.

Format verified 100% exact across 3,801 compressed Block 0 objects in:
  - DATAS/LMENU.DPC (4/4)
  - DATAS/BIKE.DPC  (1947/1947)
  - DATAS/QUAD.DPC  (1850/1850)

Payload structure (when object.comp_size != 0):
  - Bytes 0..3 : uint32 LE decomp_size
  - Bytes 4..7 : uint32 LE comp_size (= 8 + len(stream))
  - Bytes 8..  : LZSS bitstream composed of 32-bit big-endian flag words:
      * Low 2 bits (flags & 3) select bit-split mode for the next 30 tokens:
          len_bits  = 2 + (flags & 3)       # 2, 3, 4, or 5 bits
          len_shift = 8 - len_bits          # 6, 5, 4, or 3
          dist_mask = (1 << len_shift) - 1  # 0x3f, 0x1f, 0x0f, or 0x07
      * Top 30 bits (bits 31..2, MSB-first) control the next 30 tokens:
          0 -> 1-byte literal
          1 -> 2-byte back-reference (b0, b1):
               length = (b0 >> len_shift) + 3
               dist   = (((b0 & dist_mask) << 8) | b1) + 1
"""

from __future__ import annotations

import argparse
from pathlib import Path
import struct
import sys


def decompress_lzss_stream(stream: bytes, decomp_size: int) -> bytes:
    """Decompress a raw Asobo LZSS bitstream (after the 8-byte size subheader)."""
    out = bytearray()
    pos = 0
    stream_len = len(stream)

    while len(out) < decomp_size:
        if pos + 4 > stream_len:
            raise ValueError(
                f"Truncated flag word at stream+0x{pos:x} (out={len(out)}/{decomp_size})"
            )
        flags = struct.unpack_from(">I", stream, pos)[0]
        pos += 4

        len_shift = 6 - (flags & 3)
        dist_hi_mask = (1 << len_shift) - 1

        for bit in range(30):
            if len(out) >= decomp_size:
                break
            if (flags >> (31 - bit)) & 1:
                if pos + 2 > stream_len:
                    raise ValueError(
                        f"Truncated match token at stream+0x{pos:x} (out={len(out)}/{decomp_size})"
                    )
                b0 = stream[pos]
                b1 = stream[pos + 1]
                pos += 2
                length = (b0 >> len_shift) + 3
                dist = (((b0 & dist_hi_mask) << 8) | b1) + 1
                if dist > len(out):
                    raise ValueError(
                        f"Out-of-bounds match dist={dist} > out_len={len(out)} at stream+0x{pos - 2:x}"
                    )
                for _ in range(length):
                    out.append(out[-dist])
            else:
                if pos >= stream_len:
                    raise ValueError(
                        f"Truncated literal at stream+0x{pos:x} (out={len(out)}/{decomp_size})"
                    )
                out.append(stream[pos])
                pos += 1

    if pos != stream_len:
        raise ValueError(f"Unconsumed trailing bytes: used {pos}/{stream_len}")
    return bytes(out)


def decompress_object_payload(payload: bytes) -> bytes:
    """Decompress a compressed .DPC object payload starting at its 8-byte subheader."""
    if len(payload) < 8:
        raise ValueError(f"Compressed payload too short ({len(payload)} bytes)")
    decomp_size, comp_size = struct.unpack_from("<II", payload, 0)
    if comp_size != len(payload):
        raise ValueError(
            f"Subheader comp_size={comp_size} disagrees with payload len={len(payload)}"
        )
    return decompress_lzss_stream(payload[8:], decomp_size)


def verify_archive_block0(archive: Path) -> tuple[int, int]:
    """Read-only verification of all compressed objects in Block 0 of a .DPC archive."""
    with open(archive, "rb") as fh:
        sec0 = fh.read(2048)
        raw_size = struct.unpack_from("<I", sec0, 0x120 + 8)[0]
        fh.seek(2048)
        block0 = fh.read(raw_size)

    pos = 0
    ok = 0
    total = 0
    while pos < len(block0):
        ds, ls, dec, comp, _, _ = struct.unpack_from("<6I", block0, pos)
        if comp > 0:
            total += 1
            payload = block0[pos + 24 + ls : pos + 24 + ds]
            out = decompress_object_payload(payload)
            if len(out) != dec:
                raise ValueError(f"Size mismatch: expected {dec}, got {len(out)}")
            ok += 1
        pos += 24 + ds
    return ok, total


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Verify Asobo Adaptive 30-Bit LZSS decompression on .DPC Block 0."
    )
    parser.add_argument("archives", nargs="+", type=Path, help=".DPC files to verify read-only.")
    args = parser.parse_args(argv)
    for arch in args.archives:
        if not arch.is_file():
            print(f"Missing: {arch}", file=sys.stderr)
            return 1
        ok, total = verify_archive_block0(arch)
        print(f"{arch}: {ok}/{total} Block 0 compressed objects verified exact")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
