# FUEL (2009) — Observed File Formats & Binary Structures

> **Documentation Standard:** Only directly observed byte offsets, magic bytes, file counts, and sizes are recorded as verified facts. Any hypotheses or external references not yet verified against workspace files must be explicitly labeled **Hypothesis / Unverified**.
>
> **Current Status:** Phase 3 (Step 3B — Bounded Read-Only Sample Extractor) completed on `DATAS/BIKE.DPC` and `DATAS/LMENU.DPC`. `.DPC` Block 0 object-record stream layout, uncompressed/compressed payload header structure, and custom (non-zlib) compression confirmed. Remaining `.DPC` codec details and other formats (`.bik`, `.wav`/`.sdx`, `.tsc`, `.pc`, shaders) queued next.

---

## 1. File-Extension Summary (Phase 1 Inventory)

Total workspace asset footprint: **575 files**, **4,105,389,245 bytes (3.823 GiB)** across **25 directory paths** (20 directories directly containing files, 4 intermediate parent directories, and 1 empty directory `./Profiles/Player1/Offline`).

| Extension | Count | Total Bytes | Total Size | Primary Locations | Phase 2 Inspection Status |
|---|---:|---:|---:|---|---|
| `.dpc` / `.DPC` | 150 | 2,737,977,344 | 2611.14 MiB | `DATAS/`, `WORLD/`, `RTC/` | In Progress (Sector 0/1 & Block object stream mapped) |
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
  - **Extended Header & TOC (`0x40+` — Verified via `_tools/scan_containers.py` on `WORLD/USA1.DPC`, `DATAS/BIKE.DPC`, `DATAS/QUAD.DPC`):**
  - **Sector 0 (`0x0000..0x07FF`, 2048 bytes):**
    - `0x0000..0x0036` (55 bytes): Engine/version ASCII banner (`"v1.381.67.09 - Asobo Studio - Internal Cross Technology"`).
    - `0x0037..0x00FF` (201 bytes): Zero-fill (`0x00`).
    - `0x0100..0x011F` (32 bytes, 8 × LE `uint32`):
      - `0x0100`: `1` across all 3 archives.
      - `0x0104`: Record count `N` (`5` in `USA1.DPC`, `2` in `BIKE.DPC`, `2` in `QUAD.DPC`).
      - `0x0108`, `0x010C`, `0x0110`: Sector-aligned (`% 2048 == 0`) byte sizes/offsets (`0x01195800`, `0x0070b000`, `0x03825000` in `USA1`; `0x00051000`, `0x00043800`, `0x0006d800` in `BIKE`; `0x00050800`, `0x00047800`, `0x0008b800` in `QUAD`).
      - `0x0114..0x011F`: Constants `272` (`0x110`), `380` (`0x17c`), `253` (`0xfd`) across all 3 archives.
    - `0x0120..`: `N` sequential **24-byte** records (6 × LE `uint32` fields `(f0, f1_aligned, f2_raw, f3_off_or_size, f4_id, f5_zero)`), zero-padded afterward through `0x071F`:
      - Verified arithmetic invariants across all inspected records: `f1_aligned == ceil(f2_raw / 2048) * 2048`, and `f5_zero == 0`.
      - Example (`USA1.DPC`, `N=5`): records at `0x0120`, `0x0138`, `0x0150`, `0x0168`, `0x0180`; Record 0 has `f0=3`, `f1_aligned=0x01113800`, `f2_raw=0x0111307a`, `f3=0`, `f4_id=0x958985f8`.
      - Example (`BIKE.DPC`, `N=2`): Record 0 has `f0=2173`, `f1_aligned=0x00050800`, `f2_raw=0x000501d9`, `f3=0x00000800`, `f4_id=0xd5fe72ea`; Record 1 has `f0=2011`, `f1_aligned=0x0001d000`, `f2_raw=0x0001cb76`, `f3=0x00026800`, `f4_id=0x4852b039`.
    - `0x0720..0x073F` (8 × LE `uint32`): Archive summary counts/offsets; **`0x073C` stores the exact total archive byte size** (`0x2adb8000` = `719,028,224` in `USA1.DPC`, `0x13ac6000` = `330,063,872` in `BIKE.DPC`, `0x11332800` = `288,565,248` in `QUAD.DPC`).
    - `0x0740..0x0786`: ASCII build path `"x:\Datas\$$$IncrediBuilder$$$\X##DATAS#_MASTER#OFFROAD_DATAS\Compil-PC\"`, zero-padded through `0x07BF`.
    - `0x07C0..0x07FF` (64 bytes): `0xFF` padding.
  - **Sector 1 (`0x0800+`):**
    - Begins unencrypted: `0x0800..0x080F` holds `(total, part_a, part_b, 0)` where `part_a + part_b == total` (`USA1`: `98 + 764 = 862`; `BIKE`: `4 + 41 = 45`; `QUAD`: `226 + 0 = 226`).
    - `0x0814..0x0817` matches Record 0's `f4_id` (`0x958985f8` in `USA1`, `0xd5fe72ea` in `BIKE`, `0x466fb4c2` in `QUAD`).
    - `BIKE.DPC` contains plain ASCII link strings at `0x0820+` (`V:LINK "ADD1" "BIKE_ALL_2_ADD1" DYN:1`).
  - **Compression & Payload Observations (Verified via `zlib` probe + `_tools/extract_sample.py`):**
    - Tail sectors (`file_size - 2048`) contain high-entropy binary data.
    - Direct `zlib.decompressobj()` probes at the candidate `78 9c` / `78 da` / `78 01` offsets in `DATAS/BIKE.DPC` (`0x53b7e`, `0x9bdf0`, `0xf60bd`, `0x114930`) all failed (`Error -3: invalid stored block lengths` / `invalid code lengths set`), confirming those pairs were coincidental bytes rather than zlib streams.
  - **Block Object Stream Layout (`0x0800+`, Verified across `DATAS/BIKE.DPC`, `DATAS/LMENU.DPC`, and `RTC/HUB_LAKE_POWELL.DPC`):**
    - Block 0 starts at `0x0800` and packs `Block[0].object_count` objects back-to-back with no inter-object padding (verified completely end-to-end on `DATAS/LMENU.DPC`: 5 objects spanning `0x0800..0x0ad8`, exact `raw_size = 0x2d8`).
    - Each object begins with a **24-byte header (`6 × LE uint32`)**:
      - `+0x00`: `data_size` (total bytes following the 24-byte header)
      - `+0x04`: `link_size`
      - `+0x08`: `decomp_size` (`0` when all payload resides in `link_size`)
      - `+0x0C`: `comp_size` (`0` when uncompressed; non-zero when compressed)
      - `+0x10`: `class_crc` (type CRC, e.g. `0x52f79f96` for `"RTC"` / link nodes, `0x52b12eb5` for transform nodes)
      - `+0x14`: `object_crc` (unique object CRC; Object 0 matches `Block[0].first_crc` in Sector 0)
    - **Extracted Sample Findings (`_tools/extract_sample.py` into `_extracted_samples/`):**
      - `DATAS/BIKE.DPC` Entry 0 (`0x0800`, 69 B total, uncompressed): `class_crc=0x52f79f96`, `object_crc=0xd5fe72ea`; contains length-prefixed ASCII link text (`V:LINK "ADD1" "BIKE_ALL_2_ADD1" DYN:1`).
      - `DATAS/BIKE.DPC` Entries 1 & 2 (`0x0845`, `0x08e3`, 158 B each, uncompressed): `class_crc=0x52b12eb5`, `link_size=0x86`, `comp_size=0`; contain little-endian IEEE-754 `float32` transform/node data (`0x3f800000` = `1.0`, `0x80000000` = `-0.0`).
      - `DATAS/LMENU.DPC` Entries 1 & 2 (`0x082c`, `0x0869`, 61 B and 96 B, **compressed**): `comp_size=0x21` (`decomp_size=0x45`) and `comp_size=0x44` (`decomp_size=0xac`). The compressed body begins with an 8-byte subheader `[u32 decomp_size, u32 comp_size]` followed by a custom LZ-style compressed bitstream (not zlib); Entry 1 also contains `0x3f2aaaaa` (`~0.6667`, UI/aspect scalar) near the end.
    - **Next `.DPC` Steps:** Identify the custom LZ decompression algorithm used in `comp_size != 0` blocks and map texture/mesh `class_crc` types relevant to Adreno 650 rendering.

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
