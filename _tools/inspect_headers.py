#!/usr/bin/env python3
"""Read-only header & magic-byte inspector for FUEL (2009) data files.

Walks the workspace, selects the N largest non-executable data files,
opens each strictly in read-only binary mode ('rb'), and prints:
  - File path and byte size
  - First 64 bytes (configurable) in hex and ASCII
  - Any repeating 4-byte and 8-byte patterns within the header window
"""

from __future__ import annotations

import argparse
import collections
import os
from pathlib import Path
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


def iter_data_files(root: Path) -> list[tuple[int, Path]]:
    """Collect (size_bytes, path) for non-executable files under root."""
    results: list[tuple[int, Path]] = []
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames[:] = sorted(d for d in dirnames if d not in IGNORED_DIRS)
        for name in filenames:
            path = Path(dirpath) / name
            if path.suffix.lower() in EXECUTABLE_EXTENSIONS:
                continue
            try:
                size = path.lstat().st_size
            except OSError:
                continue
            results.append((size, path))
    results.sort(key=lambda item: (-item[0], str(item[1])))
    return results


def format_hex_ascii(data: bytes, bytes_per_line: int = 16) -> list[str]:
    """Return classic offset + hex + ASCII lines for a byte buffer."""
    lines: list[str] = []
    for offset in range(0, len(data), bytes_per_line):
        chunk = data[offset : offset + bytes_per_line]
        hex_left = " ".join(f"{b:02x}" for b in chunk[:8])
        hex_right = " ".join(f"{b:02x}" for b in chunk[8:])
        hex_col = f"{hex_left:<23s}  {hex_right:<23s}"
        ascii_col = "".join(chr(b) if 32 <= b < 127 else "." for b in chunk)
        lines.append(f"  {offset:04x}: {hex_col}  |{ascii_col}|")
    return lines


def find_repeating_patterns(data: bytes, width: int) -> tuple[dict[bytes, list[int]], dict[bytes, list[int]]]:
    """Find repeating N-byte sequences at aligned and any-byte offsets."""
    aligned: dict[bytes, list[int]] = collections.defaultdict(list)
    for off in range(0, len(data) - width + 1, width):
        aligned[data[off : off + width]].append(off)

    sliding: dict[bytes, list[int]] = collections.defaultdict(list)
    for off in range(0, len(data) - width + 1):
        sliding[data[off : off + width]].append(off)

    rep_aligned = {k: v for k, v in aligned.items() if len(v) > 1}
    rep_sliding = {k: v for k, v in sliding.items() if len(v) > 1}
    return rep_aligned, rep_sliding


def format_pattern_summary(
    rep_aligned: dict[bytes, list[int]],
    rep_sliding: dict[bytes, list[int]],
    width: int,
) -> list[str]:
    """Format repeating pattern findings concisely."""
    lines: list[str] = []
    if not rep_aligned and not rep_sliding:
        lines.append(f"  Repeating {width}-byte patterns: none detected")
        return lines

    lines.append(f"  Repeating {width}-byte patterns:")
    if rep_aligned:
        for pat, offs in sorted(rep_aligned.items(), key=lambda x: (-len(x[1]), x[1][0])):
            tag = " (zero-fill)" if pat == b"\x00" * width else ""
            off_str = ", ".join(f"0x{o:02x}" for o in offs)
            lines.append(
                f"    [aligned] {pat.hex(' ')} x{len(offs)} at [{off_str}]{tag}"
            )
    else:
        lines.append("    [aligned] none")

    extra_sliding = {
        pat: offs
        for pat, offs in rep_sliding.items()
        if pat not in rep_aligned or offs != rep_aligned[pat]
    }
    if extra_sliding:
        for pat, offs in sorted(extra_sliding.items(), key=lambda x: (-len(x[1]), x[1][0])):
            tag = " (zero-fill)" if pat == b"\x00" * width else ""
            off_str = ", ".join(f"0x{o:02x}" for o in offs)
            lines.append(
                f"    [unaligned] {pat.hex(' ')} x{len(offs)} at [{off_str}]{tag}"
            )
    return lines


def inspect_file(path: Path, size: int, header_bytes: int) -> None:
    """Open file strictly read-only ('rb') and print header diagnostics."""
    with open(path, "rb") as fh:
        header = fh.read(header_bytes)

    mib = size / (1024 * 1024)
    print(f"=== {path} ===")
    print(f"Size: {size:,} bytes ({mib:.2f} MiB) | Read: {len(header)} bytes")
    print("First 64 bytes (hex & ASCII):" if header_bytes == 64 else f"First {len(header)} bytes (hex & ASCII):")
    for line in format_hex_ascii(header):
        print(line)

    for width in (4, 8):
        rep_aligned, rep_sliding = find_repeating_patterns(header, width)
        for line in format_pattern_summary(rep_aligned, rep_sliding, width):
            print(line)
    print()


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Read-only binary header inspector for FUEL data files."
    )
    parser.add_argument(
        "--root",
        type=Path,
        default=Path("."),
        help="Workspace root to scan (default: current directory).",
    )
    parser.add_argument(
        "--top",
        type=int,
        default=5,
        help="Number of largest non-executable files to inspect (default: 5).",
    )
    parser.add_argument(
        "--bytes",
        type=int,
        default=64,
        help="Number of header bytes to read per file (default: 64).",
    )
    args = parser.parse_args(argv)

    candidates = iter_data_files(args.root)
    targets = candidates[: args.top]
    if not targets:
        print("No non-executable data files found.", file=sys.stderr)
        return 1

    print(f"Inspecting top {len(targets)} largest non-executable data files (read-only 'rb'):\n")
    for size, path in targets:
        inspect_file(path, size, args.bytes)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
