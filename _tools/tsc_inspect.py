#!/usr/bin/env python3
"""Read-only .tsc script & .pc localization/input indexer (Step 3F).

Streams all .tsc and .pc files line-by-line (bounded memory) to catalog:
  - File/line/byte totals across root, GameTsc/, Param/, trtext/, and Input/
  - Top Asobo script directives (e.g. CreatePage, AddMenuItem*, EMD_*, VehiclePP)
  - Referenced asset extensions (.dpc, .bik, .wav, .sdx, .tsc)
  - UI/resolution/aspect-ratio/FOV cues & virtual canvas bounds (device-agnostic,
    with optional 2880x1800 16:10 primary test scaling notes)
  - Localization string table counts in trtext/*.pc and Input/input.PC inspection
"""

from __future__ import annotations

import argparse
import collections
import os
from pathlib import Path
import re

IGNORED_DIRS = {".git", "_tools", "_extracted", "_extracted_samples", "_work", "_output", "build"}
ASSET_REF_RE = re.compile(r'([A-Za-z0-9_./\\-]+\.(?:dpc|bik|wav|sdx|tsc|vhl|phl))', re.IGNORECASE)
UI_LAYOUT_RE = re.compile(
    r'\b(CreatePage|SetViewport|SetRatio|Ratio|Aspect|FOV|Resolution|Screen|16:9|16:10|4:3|720|1080|480)\b',
    re.IGNORECASE,
)
TT_RE = re.compile(r'^\s*TT\s+(\d+)\s+"(.*)"\s*$')


def iter_files(root: Path, exts: set[str]) -> list[Path]:
    out: list[Path] = []
    for dp, dns, fns in os.walk(root):
        dns[:] = sorted(d for d in dns if d not in IGNORED_DIRS)
        for fn in sorted(fns):
            p = Path(dp) / fn
            if p.suffix.lower() in exts:
                out.append(p)
    return out


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Read-only .tsc and .pc indexer.")
    parser.add_argument("--root", type=Path, default=Path("."), help="Workspace root.")
    parser.add_argument(
        "--subpath",
        type=Path,
        default=None,
        help="Optional subdirectory under --root to scan (e.g. GameTsc/Interface).",
    )
    args = parser.parse_args(argv)

    scan_root = args.root / args.subpath if args.subpath else args.root
    tsc_files = iter_files(scan_root, {".tsc"})
    pc_files = iter_files(scan_root, {".pc"})

    tsc_lines = 0
    tsc_bytes = 0
    directives: collections.Counter[str] = collections.Counter()
    asset_ext_refs: collections.Counter[str] = collections.Counter()
    sample_refs: dict[str, list[str]] = collections.defaultdict(list)
    ui_pages: list[str] = []
    layout_hits: list[tuple[str, int, str]] = []
    rect_bounds = [0, 0]  # max (x+w), (y+h) observed on AddMenuItem* rects

    for p in tsc_files:
        sz = p.lstat().st_size
        tsc_bytes += sz
        with open(p, "rb") as fh:
            for lineno, raw_line in enumerate(fh, 1):
                tsc_lines += 1
                line = raw_line.decode("latin-1", errors="replace").strip()
                if not line or line.startswith("//") or line.startswith(";"):
                    continue
                tok = line.split(None, 1)[0]
                if tok.isidentifier() or "_" in tok:
                    directives[tok] += 1
                if tok == "CreatePage":
                    parts = line.split(None, 2)
                    if len(parts) >= 2:
                        ui_pages.append(parts[1])
                elif tok.startswith("AddMenuItem"):
                    parts = line.split()
                    # Heuristic: extract integer x y w h near columns 4..8
                    ints = [int(x) for x in parts[4:8] if x.lstrip("-").isdigit()]
                    if len(ints) == 4:
                        x, y, w, h = ints
                        if 0 <= x + w <= 4096 and 0 <= y + h <= 4096:
                            rect_bounds[0] = max(rect_bounds[0], x + w)
                            rect_bounds[1] = max(rect_bounds[1], y + h)
                for m in ASSET_REF_RE.finditer(line):
                    ref = m.group(1)
                    ext = Path(ref).suffix.lower()
                    asset_ext_refs[ext] += 1
                    if len(sample_refs[ext]) < 4 and ref not in sample_refs[ext]:
                        sample_refs[ext].append(ref)
                if len(layout_hits) < 20 and ("Interface" in str(p) or p.name in ("resrce.tsc", "menu.tsc", "clone.tsc")):
                    if UI_LAYOUT_RE.search(line) and tok != "CreatePage":
                        layout_hits.append((str(p), lineno, line[:100]))

    print(f"=== .tsc Script & Parameter Inventory ({len(tsc_files)} files, {tsc_lines:,} lines, {tsc_bytes:,} B) ===")
    print("Top 15 directives:")
    for cmd, cnt in directives.most_common(15):
        print(f"  {cmd:28s}: {cnt:6,d}")

    print("\nReferenced asset extensions in .tsc:")
    for ext, cnt in asset_ext_refs.most_common():
        print(f"  {ext:6s}: {cnt:5d} refs | samples={sample_refs[ext]}")

    print(f"\nInterface CreatePage count: {len(ui_pages)} | sample pages: {ui_pages[:15]}")
    if rect_bounds[0] > 0 and rect_bounds[1] > 0:
        print(
            f"Observed UI virtual canvas bounds: {rect_bounds[0]}x{rect_bounds[1]} "
            f"(portable fit: preserve aspect & anchor/letterbox; e.g. 2880x1800 16:10 -> "
            f"2.25x width = 2880x1620 HUD + 90px top/bottom margin)"
        )
    if layout_hits:
        print("Sample UI/layout/aspect cues:")
        for fp, ln, txt in layout_hits[:10]:
            print(f"  {fp}:{ln}: {txt}")

    print(f"\n=== .pc Files ({len(pc_files)} files) ===")
    for p in pc_files:
        sz = p.lstat().st_size
        with open(p, "rb") as fh:
            head = fh.read(64)
        if b"\x00" in head[:32] or sum(1 for b in head if 32 <= b < 127 or b in (9, 10, 13)) < len(head) * 0.8:
            print(f"  {p} ({sz:,} B): BINARY head={head[:24].hex(' ')}")
        else:
            tt_count = 0
            sample_tt = ""
            with open(p, "rb") as fh:
                for raw_line in fh:
                    line = raw_line.decode("latin-1", errors="replace").strip()
                    m = TT_RE.match(line)
                    if m:
                        tt_count += 1
                        if tt_count == 5:
                            sample_tt = f"TT {m.group(1)} {m.group(2)[:40]!r}"
            print(f"  {p} ({sz:,} B): TEXT TT_entries={tt_count:,d} | sample={sample_tt}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
