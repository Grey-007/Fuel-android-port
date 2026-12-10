#!/usr/bin/env python3
"""Read-only PE32 x86 static analysis & function/IAT boundary exporter for FUEL.exe (Phase 7 Step 7A)."""

import argparse
import struct
import sys
from pathlib import Path


def read_cstr(buf: bytes, off: int, max_len: int = 128) -> str:
    if off < 0 or off >= len(buf):
        return ""
    end = buf.find(b"\x00", off, min(len(buf), off + max_len))
    if end < 0:
        end = min(len(buf), off + max_len)
    return buf[off:end].decode("ascii", errors="replace")


def rva_to_off(sections, rva: int) -> int:
    for s in sections:
        vstart = s["vaddr"]
        vend = vstart + max(s["vsize"], s["rsize"])
        if vstart <= rva < vend:
            return s["roff"] + (rva - vstart)
    return -1


def parse_pe32(path: Path):
    data = path.read_bytes()
    if len(data) < 0x100 or data[:2] != b"MZ":
        raise ValueError("Not a valid MZ executable")
    pe_off = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe_off : pe_off + 4] != b"PE\x00\x00":
        raise ValueError("Missing PE signature")

    machine, num_sec, ts, _, _, opt_size, chars = struct.unpack_from("<HHIIIHH", data, pe_off + 4)
    opt_off = pe_off + 24
    opt_magic = struct.unpack_from("<H", data, opt_off)[0]
    if opt_magic != 0x010B:
        raise ValueError(f"Expected PE32 (0x010B), got 0x{opt_magic:04x}")

    entry_rva = struct.unpack_from("<I", data, opt_off + 16)[0]
    image_base = struct.unpack_from("<I", data, opt_off + 28)[0]
    imp_rva, imp_size = struct.unpack_from("<II", data, opt_off + 96 + 8)

    sec_off = opt_off + opt_size
    sections = []
    for i in range(num_sec):
        so = sec_off + i * 40
        raw_name, vsize, vaddr, rsize, roff, _, _, _, schars = struct.unpack_from("<8sIIIIIIHI", data, so)
        sections.append({
            "name": raw_name.split(b"\x00", 1)[0].decode("ascii", errors="replace"),
            "vsize": vsize,
            "vaddr": vaddr,
            "rsize": rsize,
            "roff": roff,
            "chars": schars,
        })

    imports = []
    imp_off = rva_to_off(sections, imp_rva)
    if imp_off >= 0:
        cur = imp_off
        while cur + 20 <= len(data):
            oft, tds, fwd, name_rva, ft = struct.unpack_from("<IIIII", data, cur)
            cur += 20
            if name_rva == 0 and ft == 0:
                break
            dll_off = rva_to_off(sections, name_rva)
            dll_name = read_cstr(data, dll_off) if dll_off >= 0 else "<unknown>"
            thunk_rva = oft if oft != 0 else ft
            thunk_off = rva_to_off(sections, thunk_rva)
            slot_idx = 0
            entries = []
            while thunk_off >= 0 and thunk_off + 4 <= len(data):
                val = struct.unpack_from("<I", data, thunk_off)[0]
                if val == 0:
                    break
                iat_va = image_base + ft + slot_idx * 4
                if val & 0x80000000:
                    sym = f"ord#{val & 0xFFFF}"
                else:
                    hn_off = rva_to_off(sections, val)
                    sym = read_cstr(data, hn_off + 2) if hn_off >= 0 else f"rva_0x{val:x}"
                entries.append((sym, iat_va))
                thunk_off += 4
                slot_idx += 1
            imports.append((dll_name, entries))

    text_sec = next((s for s in sections if s["name"] == ".text"), None)
    call_sites = 0
    iat_calls = 0
    if text_sec:
        tb = data[text_sec["roff"] : text_sec["roff"] + text_sec["rsize"]]
        call_sites = tb.count(b"\xe8")
        iat_calls = tb.count(b"\xff\x15")

    return {
        "size": len(data),
        "machine": machine,
        "timestamp": ts,
        "image_base": image_base,
        "entry_rva": entry_rva,
        "entry_va": image_base + entry_rva,
        "sections": sections,
        "imports": imports,
        "text_e8_candidates": call_sites,
        "text_ff15_iat_calls": iat_calls,
    }


def main() -> int:
    ap = argparse.ArgumentParser(description="Read-only PE32 FUEL.exe boundary & IAT lifter")
    ap.add_argument("exe", nargs="?", default="FUEL.exe", help="Path to FUEL.exe")
    args = ap.parse_args()

    p = Path(args.exe)
    if not p.is_file():
        print(f"[INFO] Executable '{p}' not found (asset-free mode); exiting cleanly.", file=sys.stderr)
        return 0

    info = parse_pe32(p)
    print(f"PE32: {p} ({info['size']:,} B) machine=0x{info['machine']:04x} "
          f"ImageBase=0x{info['image_base']:08x} EntryVA=0x{info['entry_va']:08x} "
          f"(RVA=0x{info['entry_rva']:08x})")
    print("Sections:")
    for s in info["sections"]:
        print(f"  {s['name']:<8} VA=0x{info['image_base'] + s['vaddr']:08x} "
              f"VSize=0x{s['vsize']:08x} RawOff=0x{s['roff']:08x} RawSize=0x{s['rsize']:08x}")

    print(f"Code scan (.text): 0xE8_direct_calls~={info['text_e8_candidates']:,}, "
          f"0xFF15_indirect_iat~={info['text_ff15_iat_calls']:,}")
    target_dlls = {"d3d9.dll", "d3dx9_39.dll", "binkw32.dll", "DSOUND.dll",
                   "WINMM.dll", "DINPUT8.dll", "XINPUT1_3.dll", "xlive.dll"}
    print("Key Shimmed IAT Bindings:")
    for dll, entries in info["imports"]:
        if dll in target_dlls:
            sample = ", ".join(f"{sym}@0x{va:08x}" for sym, va in entries[:4])
            print(f"  {dll:<14} ({len(entries):2d} imports): {sample}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
