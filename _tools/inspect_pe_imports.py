#!/usr/bin/env python3
"""Read-only PE32/PE32+ header & Import Directory inspector (Phase 2).

Opens target Windows PE binaries strictly read-only ('rb') to report:
  - Machine architecture, subsystem, PE32/PE32+ magic, timestamp, EntryPoint RVA
  - Section table (names, virtual/raw offsets & sizes, characteristics)
  - Imported DLLs and imported API counts/names (highlighting DirectX/audio/input)
"""

from __future__ import annotations

import argparse
from pathlib import Path
import struct
import sys

MACHINE_NAMES = {
    0x014C: "x86 (i386)",
    0x8664: "x86-64 (AMD64)",
    0x01C0: "ARM",
    0xAA64: "ARM64",
}

SUBSYSTEM_NAMES = {
    1: "Native",
    2: "Windows GUI",
    3: "Windows CUI (Console)",
}


def rva_to_offset(rva: int, sections: list[tuple[str, int, int, int, int]]) -> int | None:
    """Translate an RVA to a raw file offset using the PE section table."""
    for _, vaddr, vsize, raw_ptr, raw_size in sections:
        span = max(vsize, raw_size)
        if vaddr <= rva < vaddr + span:
            rel = rva - vaddr
            if rel < raw_size:
                return raw_ptr + rel
            return None
    return None


def read_cstr(fh, offset: int, max_len: int = 256) -> str:
    """Read a null-terminated ASCII string at file offset."""
    fh.seek(offset)
    buf = fh.read(max_len)
    end = buf.find(b"\x00")
    if end != -1:
        buf = buf[:end]
    return buf.decode("ascii", errors="replace")


def parse_pe(path: Path, show_all_funcs: bool = False) -> None:
    """Parse PE headers and Import Table strictly read-only."""
    size = path.lstat().st_size
    with open(path, "rb") as fh:
        dos = fh.read(64)
        if len(dos) < 64 or dos[:2] != b"MZ":
            print(f"{path}: Not a valid MZ/PE executable")
            return
        pe_off = struct.unpack_from("<I", dos, 0x3C)[0]
        fh.seek(pe_off)
        sig_coff = fh.read(24)
        if len(sig_coff) < 24 or sig_coff[:4] != b"PE\x00\x00":
            print(f"{path}: Missing PE signature at 0x{pe_off:x}")
            return

        machine, num_sections, timedate, _, _, opt_size, characteristics = struct.unpack_from(
            "<HHIIIHH", sig_coff, 4
        )
        opt = fh.read(opt_size)
        if len(opt) < 96:
            print(f"{path}: Truncated Optional Header ({len(opt)} bytes)")
            return

        opt_magic = struct.unpack_from("<H", opt, 0)[0]
        is_pe32_plus = opt_magic == 0x20B
        entry_rva = struct.unpack_from("<I", opt, 16)[0]
        image_base = struct.unpack_from("<Q" if is_pe32_plus else "<I", opt, 24 if is_pe32_plus else 28)[0]
        subsystem = struct.unpack_from("<H", opt, 68)[0]
        dd_off = 112 if is_pe32_plus else 96
        num_rvas = struct.unpack_from("<I", opt, dd_off - 4)[0]

        import_rva, import_size = (0, 0)
        if num_rvas >= 2 and dd_off + 16 <= len(opt):
            import_rva, import_size = struct.unpack_from("<II", opt, dd_off + 8)

        sections: list[tuple[str, int, int, int, int]] = []
        sec_table = fh.read(num_sections * 40)
        for i in range(num_sections):
            base = i * 40
            raw_name = sec_table[base : base + 8].split(b"\x00", 1)[0]
            name = raw_name.decode("ascii", errors="replace")
            vsize, vaddr, raw_size, raw_ptr = struct.unpack_from("<IIII", sec_table, base + 8)
            sections.append((name, vaddr, vsize, raw_ptr, raw_size))

        print(f"=== {path} ({size:,} bytes) ===")
        print(
            f"  Format   : {'PE32+' if is_pe32_plus else 'PE32'} | "
            f"Machine: {MACHINE_NAMES.get(machine, hex(machine))} | "
            f"Subsystem: {SUBSYSTEM_NAMES.get(subsystem, hex(subsystem))}"
        )
        print(
            f"  ImageBase: 0x{image_base:08x} | EntryPoint RVA: 0x{entry_rva:08x} | "
            f"Timestamp: 0x{timedate:08x} | Characteristics: 0x{characteristics:04x}"
        )
        print(f"  Sections ({len(sections)}):")
        for name, vaddr, vsize, raw_ptr, raw_size in sections:
            print(
                f"    {name:8s}  VAddr=0x{vaddr:08x} VSize=0x{vsize:08x}  "
                f"RawPtr=0x{raw_ptr:08x} RawSize=0x{raw_size:08x}"
            )

        if import_rva == 0:
            print("  Imports  : none")
            return

        imp_off = rva_to_offset(import_rva, sections)
        if imp_off is None:
            print(f"  Imports  : RVA 0x{import_rva:08x} unmapped")
            return

        dll_entries: list[tuple[str, list[str]]] = []
        idx = 0
        while True:
            fh.seek(imp_off + idx * 20)
            desc = fh.read(20)
            if len(desc) < 20:
                break
            ilt_rva, _, _, name_rva, iat_rva = struct.unpack("<IIIII", desc)
            if ilt_rva == 0 and name_rva == 0 and iat_rva == 0:
                break
            name_off = rva_to_offset(name_rva, sections)
            dll_name = read_cstr(fh, name_off) if name_off is not None else f"<rva:0x{name_rva:x}>"

            thunk_rva = ilt_rva if ilt_rva != 0 else iat_rva
            thunk_off = rva_to_offset(thunk_rva, sections)
            funcs: list[str] = []
            if thunk_off is not None:
                stride = 8 if is_pe32_plus else 4
                fmt = "<Q" if is_pe32_plus else "<I"
                ord_flag = 1 << 63 if is_pe32_plus else 1 << 31
                t_idx = 0
                while t_idx < 4096:
                    fh.seek(thunk_off + t_idx * stride)
                    val = struct.unpack(fmt, fh.read(stride))[0]
                    if val == 0:
                        break
                    if val & ord_flag:
                        funcs.append(f"Ordinal#{val & 0xFFFF}")
                    else:
                        hint_off = rva_to_offset(val & 0x7FFFFFFF, sections)
                        if hint_off is not None:
                            funcs.append(read_cstr(fh, hint_off + 2))
                        else:
                            funcs.append(f"<rva:0x{val:x}>")
                    t_idx += 1
            dll_entries.append((dll_name, funcs))
            idx += 1

        print(f"  Imported DLLs ({len(dll_entries)}):")
        for dll_name, funcs in dll_entries:
            preview = ", ".join(funcs) if show_all_funcs or len(funcs) <= 10 else (
                ", ".join(funcs[:10]) + f", ... (+{len(funcs) - 10} more)"
            )
            print(f"    - {dll_name} ({len(funcs)} imports): {preview}")
    print()


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Read-only PE header & import table inspector.")
    parser.add_argument(
        "targets",
        nargs="*",
        type=Path,
        default=[Path("FUEL.exe"), Path("binkw32.dll"), Path("xlive.dll")],
        help="PE binaries to inspect (default: FUEL.exe, binkw32.dll, xlive.dll).",
    )
    parser.add_argument(
        "--all-imports",
        action="store_true",
        help="Print all imported function names per DLL.",
    )
    args = parser.parse_args(argv)
    for t in args.targets:
        if t.is_file():
            parse_pe(t, show_all_funcs=args.all_imports)
        else:
            print(f"Missing target: {t}", file=sys.stderr)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
