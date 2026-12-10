#!/usr/bin/env python3
"""Read-only HLSL shader inventory & Adreno 650 migration analyzer (Step 3E).

Scans shaders/ (.vhl, .phl, .h, .psh) strictly read-only to report:
  - File/line/byte counts by shader extension
  - #include dependency frequency
  - Entrypoint signatures (vh_*, ph_*, main, etc.)
  - DX9 HLSL intrinsic / register / semantic usage relevant to SPIR-V / Adreno 650
"""

from __future__ import annotations

import argparse
import collections
from pathlib import Path
import re
import sys

INCLUDE_RE = re.compile(r'^\s*#\s*include\s+"([^"]+)"', re.MULTILINE)
ENTRY_RE = re.compile(r'^\s*(?:void|float[234]?|half[234]?)\s+((?:vh|ph|vs|ps)_[A-Za-z0-9_]+|main)\s*\(', re.MULTILINE)
DX9_FEATURES = {
    "tex2D": re.compile(r"\btex2D\s*\("),
    "tex2Dproj": re.compile(r"\btex2Dproj\s*\("),
    "tex2Dlod": re.compile(r"\btex2Dlod\s*\("),
    "tex2Dgrad": re.compile(r"\btex2Dgrad\s*\("),
    "texCUBE": re.compile(r"\btexCUBE\s*\("),
    "tex3D": re.compile(r"\btex3D\s*\("),
    "register_c_or_s": re.compile(r"\bregister\s*\(\s*[csb]\d+\s*\)"),
    "clip": re.compile(r"\bclip\s*\("),
    "ddx_ddy": re.compile(r"\bdd[xy]\s*\("),
    "VPOS": re.compile(r"\bVPOS\b"),
    "VFACE": re.compile(r"\bVFACE\b"),
    "half_precision": re.compile(r"\bhalf[1-4]?\b"),
    "fixed_precision": re.compile(r"\bfixed[1-4]?\b"),
    "asm_block": re.compile(r"\basm\s*\{"),
}


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Read-only HLSL shader inventory.")
    parser.add_argument("--dir", type=Path, default=Path("shaders"), help="Shaders directory.")
    args = parser.parse_args(argv)

    if not args.dir.is_dir():
        print(f"Missing directory: {args.dir}", file=sys.stderr)
        return 1

    ext_counts: collections.Counter[str] = collections.Counter()
    ext_bytes: collections.Counter[str] = collections.Counter()
    ext_lines: collections.Counter[str] = collections.Counter()
    includes: collections.Counter[str] = collections.Counter()
    feature_files: collections.Counter[str] = collections.Counter()
    entrypoints: dict[str, list[str]] = {}

    files = sorted(p for p in args.dir.iterdir() if p.is_file())
    for p in files:
        ext = p.suffix.lower() or "<none>"
        raw = p.read_bytes()
        text = raw.decode("latin-1", errors="replace")
        ext_counts[ext] += 1
        ext_bytes[ext] += len(raw)
        ext_lines[ext] += text.count("\n") + 1

        for inc in INCLUDE_RE.findall(text):
            includes[inc] += 1

        if ext in (".vhl", ".phl"):
            eps = ENTRY_RE.findall(text)
            entrypoints[p.name] = eps

        for fname, pat in DX9_FEATURES.items():
            if pat.search(text):
                feature_files[fname] += 1

    print(f"=== HLSL Shader Inventory ({args.dir}, {len(files)} files) ===")
    for ext in sorted(ext_counts):
        print(
            f"  {ext:6s}: files={ext_counts[ext]:3d}  lines={ext_lines[ext]:6d}  "
            f"bytes={ext_bytes[ext]:7,d}"
        )

    print("\nTop #include headers:")
    for inc, cnt in includes.most_common(12):
        print(f"  {inc:28s}: {cnt:3d} references")

    print("\nDX9 / HLSL Feature Footprint (file count):")
    for fname, cnt in feature_files.most_common():
        print(f"  {fname:18s}: {cnt:3d} files")

    total_eps = sum(len(v) for v in entrypoints.values())
    print(f"\nDetected Vertex/Pixel Entrypoints ({total_eps} across {len(entrypoints)} .vhl/.phl files):")
    for fname, eps in sorted(entrypoints.items())[:15]:
        print(f"  {fname:24s}: {', '.join(eps) if eps else '<none matched>'}")
    if len(entrypoints) > 15:
        print(f"  ... (+{len(entrypoints) - 15} more .vhl/.phl files)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
