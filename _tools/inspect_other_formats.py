#!/usr/bin/env python3
"""Read-only Phase 2 format survey for non-DPC assets and RTC/.DPC variants.

Inspects representative samples of:
  - .bik (VIDEOS/720P/)
  - .wav (MUSIC/) and .sdx (MUSIC/DIALOG/)
  - .tsc (root, GameTsc/Interface/, GameTsc/Story/)
  - .pc (trtext/ and any other)
  - shaders/ (.vhl, .phl, .h, .psh)
  - Param/, AutoMesh/, WORLD/ non-DPC, root config files (dfe, DftMap.map, *.cfg)
  - RTC/*.DPC Sector 0 comparison vs DATAS/ & WORLD/
"""

from __future__ import annotations

import argparse
import os
from pathlib import Path
import struct


def preview_bytes(path: Path, n: int = 64) -> tuple[int, bytes]:
    sz = path.lstat().st_size
    with open(path, "rb") as fh:
        return sz, fh.read(n)


def format_ascii_or_hex(data: bytes) -> str:
    printable = sum(1 for b in data if b in (9, 10, 13) or 32 <= b < 127)
    ratio = printable / max(1, len(data))
    if ratio >= 0.85 and b"\x00" not in data:
        snippet = data.decode("utf-8", errors="replace").replace("\r\n", "\\n").replace("\n", "\\n")
        return f"TEXT ({ratio*100:.0f}% printable): {snippet[:120]!r}"
    lines = []
    for off in range(0, len(data), 16):
        row = data[off : off + 16]
        hl = " ".join(f"{b:02x}" for b in row[:8])
        hr = " ".join(f"{b:02x}" for b in row[8:])
        asc = "".join(chr(b) if 32 <= b < 127 else "." for b in row)
        lines.append(f"    {off:04x}: {hl:<23s}  {hr:<23s}  |{asc}|")
    return "BINARY:\n" + "\n".join(lines)


def first_files_by_glob(pattern_dir: Path, ext: str | None = None, limit: int = 2) -> list[Path]:
    out: list[Path] = []
    if not pattern_dir.exists():
        return out
    for dp, _, fns in os.walk(pattern_dir):
        for fn in sorted(fns):
            p = Path(dp) / fn
            if ext is None or p.suffix.lower() == ext.lower():
                out.append(p)
    out.sort(key=lambda p: (-p.lstat().st_size, str(p)))
    return out[:limit]


def main() -> int:
    groups: list[tuple[str, list[Path]]] = [
        ("VIDEOS (.bik)", first_files_by_glob(Path("VIDEOS"), ".bik", 2)),
        ("MUSIC (.wav)", first_files_by_glob(Path("MUSIC"), ".wav", 2)),
        ("DIALOG (.sdx)", first_files_by_glob(Path("MUSIC/DIALOG"), ".sdx", 2)),
        (
            "SCRIPTS (.tsc)",
            [Path("clone.tsc"), Path("resrce.tsc")]
            + first_files_by_glob(Path("GameTsc/Story"), ".tsc", 1)
            + first_files_by_glob(Path("GameTsc/Interface"), ".tsc", 1),
        ),
        ("LOCALIZATION (.pc)", first_files_by_glob(Path("trtext"), ".pc", 2)),
        (
            "SHADERS (.vhl/.phl/.h/.psh)",
            first_files_by_glob(Path("shaders"), ".vhl", 1)
            + first_files_by_glob(Path("shaders"), ".phl", 1)
            + first_files_by_glob(Path("shaders"), ".h", 1)
            + first_files_by_glob(Path("shaders"), ".psh", 1),
        ),
        (
            "PARAM / AUTOMESH / WORLD non-DPC / ROOT CFGs",
            first_files_by_glob(Path("Param"), None, 3)
            + first_files_by_glob(Path("AutoMesh"), None, 2)
            + [
                p
                for p in sorted(Path("WORLD").iterdir())
                if p.is_file() and p.suffix.lower() != ".dpc"
            ][:3]
            + [Path("dfe"), Path("DftMap.map"), Path("FUEL.exe.cfg"), Path("setup.cfg")],
        ),
    ]

    for title, paths in groups:
        print(f"=== {title} ===")
        for p in paths:
            if not p.is_file():
                continue
            sz, data = preview_bytes(p, 64)
            print(f"  {p} ({sz:,} bytes)")
            print(f"  {format_ascii_or_hex(data)}")
        print()

    # Cross-compare RTC/*.DPC Sector 0 headers against DATAS/WORLD
    rtc_dpcs = first_files_by_glob(Path("RTC"), ".dpc", 2)
    print("=== RTC/*.DPC Sector 0 Comparison ===")
    for p in rtc_dpcs:
        sz = p.lstat().st_size
        with open(p, "rb") as fh:
            sec0 = fh.read(2048)
        banner = sec0[:0x40].split(b"\x00", 1)[0].decode("ascii", errors="replace")
        ver, nrec = struct.unpack_from("<II", sec0, 0x100)
        c1, c2, c3 = struct.unpack_from("<III", sec0, 0x114)
        decl_sz = struct.unpack_from("<I", sec0, 0x73C)[0]
        bpath = sec0[0x740:0x7C0].split(b"\x00", 1)[0].decode("ascii", errors="replace")
        print(
            f"  {p} (size={sz:,}, mod2048={sz%2048}, 0x73c={decl_sz:,}): "
            f"banner={banner!r}, v={ver}, N={nrec}, consts=({c1},{c2},{c3}), path={bpath!r}"
        )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
