# FUEL (2009) — Observed File Formats & Binary Structures

> **Documentation Standard:** Only directly observed byte offsets, magic bytes, file counts, and sizes are recorded as verified facts. Any hypotheses or external references not yet verified against workspace files must be explicitly labeled **Hypothesis / Unverified**.
>
> **Current Status:** Phase 2 In Progress — Initial 64-byte header inspection completed on the top 5 largest non-executable data files (`.DPC` archives). Remaining `.DPC` extended headers (`0x40+`) and other file formats are queued next.

---

## 1. File-Extension Summary (Phase 1 Inventory)

Total workspace asset footprint: **575 files**, **4,105,389,245 bytes (3.823 GiB)** across **25 directory paths** (20 directories directly containing files, 4 intermediate parent directories, and 1 empty directory `./Profiles/Player1/Offline`).

| Extension | Count | Total Bytes | Total Size | Primary Locations | Phase 2 Inspection Status |
|---|---:|---:|---:|---|---|
| `.dpc` / `.DPC` | 150 | 2,737,977,344 | 2611.14 MiB | `DATAS/`, `WORLD/`, `RTC/` | In Progress (64B header verified on top 5) |
| `.bik` | 22 | 810,547,684 | 773.00 MiB | `VIDEOS/720P/` | Pending (Priority 2) |
| `.wav` | 13 | 482,050,706 | 459.72 MiB | `MUSIC/` | Pending (Priority 2) |
| `.sdx` | 6 | 53,037,956 | 50.58 MiB | `MUSIC/DIALOG/` | Pending (Priority 2) |
| `.tsc` | 231 | 9,620,203 | 9.17 MiB | Root, `GameTsc/`, `GameTsc/Interface/`, `GameTsc/Story/` | Pending (Priority 2) |
| `.exe` | 2 | 7,637,536 | 7.28 MiB | Root (`FUEL.exe`, `GameSetup.exe`) | Reference binary only |
| `.jpg` | 9 | 1,462,487 | 1.39 MiB | Root, `SetupFiles/` | Standard image (verify) |
| `.cfg` | 2 | 740,240 | 0.71 MiB | Root (`FUEL.exe.cfg`, `setup.cfg`) | Pending (Priority 3) |
| `.pc` | 7 | 711,116 | 0.68 MiB | `trtext/` (+1 elsewhere) | Pending (Priority 3) |
| `.dll` | 2 | 377,344 | 0.36 MiB | Root (`binkw32.dll`, `xlive.dll`) | Reference binary only |
| `.htm` | 6 | 340,883 | 0.33 MiB | Root (`readme*.htm`, etc.) | Standard HTML |
| `.ico` | 4 | 272,294 | 0.26 MiB | Root, `ICONS/` | Standard icon |
| `.h` | 27 | 125,766 | 0.12 MiB | `shaders/` | Pending (Priority 3) |
| `.vhl` | 35 | 110,929 | 0.11 MiB | `shaders/` | Pending (Priority 3) |
| `.phl` | 32 | 84,712 | 0.08 MiB | `shaders/` | Pending (Priority 3) |
| `.txt` | 5 | 73,161 | 0.07 MiB | `AutoGamePlay/`, `AutoMesh/`, etc. | Pending (Priority 3) |
| `.icns` | 1 | 61,795 | 0.06 MiB | `ICONS/` | Standard icon |
| `.png` | 1 | 58,913 | 0.06 MiB | Root (`thumb.png`) | Standard image |
| `.cat` | 1 | 49,043 | 0.05 MiB | Root (`FUEL.exe.cat`) | Security catalog |
| `.db` | 1 | 22,016 | 0.02 MiB | `Param/` or `Input/` (TBD in Phase 2) | Pending (Priority 3) |
| `.iwr` | 11 | 14,076 | 0.01 MiB | TBD in Phase 2 | Pending (Priority 3) |
| `<no_ext>` (`dfe`) | 1 | 12,018 | 0.01 MiB | Root (`dfe`) | Pending (Priority 3) |
| `.map` | 1 | 528 | 0.00 MiB | Root (`DftMap.map`) | Pending (Priority 3) |
| `.cdf` | 1 | 260 | 0.00 MiB | Root (`FUEL.exe.cdf`) | Pending (Priority 3) |
| `.ini` | 1 | 104 | 0.00 MiB | Root (`xlive.ini`) | Text config |
| `.css` | 1 | 79 | 0.00 MiB | Root (`Fuel.css`) | Standard CSS |
| `.psh` | 1 | 52 | 0.00 MiB | `shaders/` | Pending (Priority 3) |
| `.csv` | 1 | 0 | 0.00 MiB | Root (`generated_race.csv`) | Empty (0 bytes) |

---

## 2. Format Specifications (To Be Populated in Phase 2)

### 2.1 `.DPC` Archive Format (`WORLD/`, `DATAS/`, `RTC/`)
- **Status:** `In Progress (Phase 2 — first 64 bytes verified on top 5 files)`
- **Observed Count / Size:** 150 files, 2,737,977,344 bytes (2611.14 MiB)
- **Inspected Samples (via `_tools/inspect_headers.py`, read-only `'rb'`):**
  - `WORLD/USA1.DPC`: `719,028,224` bytes (`685.72 MiB` = `351,088 × 2048`)
  - `DATAS/BIKE.DPC`: `330,063,872` bytes (`314.77 MiB` = `161,164 × 2048`)
  - `DATAS/QUAD.DPC`: `288,565,248` bytes (`275.20 MiB` = `140,901 × 2048`)
  - `DATAS/BUGGY.DPC`: `263,133,184` bytes (`250.94 MiB` = `128,483 × 2048`)
  - `DATAS/TRUCK.DPC`: `260,831,232` bytes (`248.75 MiB` = `127,359 × 2048`)
- **Verified First 64 Bytes (`0x0000..0x003F`, identical across all 5 files):**
  ```text
  0000: 76 31 2e 33 38 31 2e 36  37 2e 30 39 20 2d 20 41  |v1.381.67.09 - A|
  0010: 73 6f 62 6f 20 53 74 75  64 69 6f 20 2d 20 49 6e  |sobo Studio - In|
  0020: 74 65 72 6e 61 6c 20 43  72 6f 73 73 20 54 65 63  |ternal Cross Tec|
  0030: 68 6e 6f 6c 6f 67 79 00  00 00 00 00 00 00 00 00  |hnology.........|
  ```
- **Observed Header Field Breakdown (`0x00..0x3F`):**
  - `0x00..0x36` (55 bytes): Unencrypted ASCII version & engine signature string: `"v1.381.67.09 - Asobo Studio - Internal Cross Technology"`.
  - `0x37..0x3F` (9 bytes): Null terminator (`0x00`) followed by zero-fill padding through `0x3F`.
- **Observed Repeating Patterns (`0x00..0x3F`):**
  - No non-zero repeating 4-byte or 8-byte patterns appear within the first 64 bytes.
  - Zero-fill (`0x00`) repeats at `0x37..0x3F`: aligned 4-byte `00 00 00 00` ×2 (`0x38`, `0x3c`), unaligned 4-byte `00 00 00 00` ×6 (`0x37..0x3c`), unaligned 8-byte `00..00` ×2 (`0x37`, `0x38`).
- **Container & Compression Observations:**
  - **2048-byte (`0x800`) Alignment:** All 5 inspected `.DPC` archives have exact integer-multiple sizes of `2048` bytes (consistent with optical/block sector alignment).
  - **Unencrypted Header Banner:** The first 64 bytes are plain ASCII + null padding with no compression magic bytes (`zlib`, `LZO`, `LZMA`, etc.) visible in `0x00..0x3F`.
  - **Extended Header & TOC (`0x40+`):** Pending next Phase 2 inspection step (`0x40..0x800`+, TOC offsets, block counts, compression flags, and `RTC/*.DPC` comparison).

### 2.2 `.bik` Video Containers (`VIDEOS/720P/`)
- **Status:** `TBD (Phase 2)`
- **Observed Count / Size:** 22 files, 810,547,684 bytes (773.00 MiB)
- **Header Layout:** *Pending Phase 2 read-only inspection.*

### 2.3 `.wav` & `.sdx` Audio Containers (`MUSIC/`, `MUSIC/DIALOG/`)
- **Status:** `TBD (Phase 2)`
- **Observed Count / Size:** `.wav`: 13 files (459.72 MiB); `.sdx`: 6 files (50.58 MiB)
- **Header Layout:** *Pending Phase 2 read-only inspection.*

### 2.4 `.tsc` Script/Resource Files
- **Status:** `TBD (Phase 2)`
- **Observed Count / Size:** 231 files, 9,620,203 bytes (9.17 MiB)
- **Encoding / Compression:** *Pending Phase 2 read-only inspection.*

### 2.5 Shaders (`.vhl`, `.phl`, `.h`, `.psh`), Localization (`.pc`), Params & Configs
- **Status:** `TBD (Phase 2)`
- **Header / Encoding:** *Pending Phase 2 read-only inspection.*
