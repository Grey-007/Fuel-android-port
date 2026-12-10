# FUEL (2009) — Observed File Formats & Binary Structures

> **Documentation Standard:** Only directly observed byte offsets, magic bytes, file counts, and sizes are recorded as verified facts. Any hypotheses or external references not yet verified against workspace files must be explicitly labeled **Hypothesis / Unverified**.
>
> **Current Status:** **Phase 2 & Phase 3 Complete** — All archive, media, script, shader, localization, config, and PE32/Direct3D 9 structures documented and verified read-only across `_tools/` (`inspect_headers.py`, `scan_containers.py`, `extract_sample.py`, `asobo_lzss.py`, `inspect_pe_imports.py`, `inspect_other_formats.py`, `dpc_inspect.py`, `sdx_inspect.py`, `dpc_unpack.py`, `shader_inspect.py`, `tsc_inspect.py`). Ready for **Phase 4** (`entrypoint -> menu -> gameplay`).

---

## 1. File-Extension Summary (Phase 1 Inventory)

Total workspace asset footprint: **575 files**, **4,105,389,245 bytes (3.823 GiB)** across **25 directory paths** (20 directories directly containing files, 4 intermediate parent directories, and 1 empty directory `./Profiles/Player1/Offline`).

| Extension | Count | Total Bytes | Total Size | Primary Locations | Phase 2 Inspection Status |
|---|---:|---:|---:|---|---|
| `.dpc` / `.DPC` | 150 | 2,737,977,344 | 2611.14 MiB | `DATAS/`, `WORLD/`, `RTC/` | Verified (Sector 0/1, Block stream, Asobo LZSS codec) |
| `.bik` | 22 | 810,547,684 | 773.00 MiB | `VIDEOS/720P/` | Verified (`BIKi` Bink Video v1, `1280×720`) |
| `.wav` | 13 | 482,050,706 | 459.72 MiB | `MUSIC/` | Verified (RIFF/WAVE PCM, 2ch, 32 kHz, 16-bit) |
| `.sdx` | 6 | 53,037,956 | 50.58 MiB | `MUSIC/DIALOG/` | Verified (`0x03eb` header + 16B TOC + `0x4000+` chunks) |
| `.tsc` | 231 | 9,620,203 | 9.17 MiB | Root, `GameTsc/`, `Param/` | Verified (Plain-text Asobo scripts & params) |
| `.exe` | 2 | 7,637,536 | 7.28 MiB | Root (`FUEL.exe`, `GameSetup.exe`) | Verified PE32 (`x86`), Direct3D 9 (`d3d9` + `d3dx9_39`) |
| `.jpg` | 9 | 1,462,487 | 1.39 MiB | Root, `SetupFiles/` | Standard image |
| `.cfg` | 2 | 740,240 | 0.71 MiB | Root (`FUEL.exe.cfg`, `setup.cfg`) | Verified (`FUEL.exe.cfg` XML; `setup.cfg` binary+UTF-16) |
| `.pc` | 7 | 711,116 | 0.68 MiB | `trtext/` (+1 elsewhere) | Verified (Plain-text `FreeLanguage` `TT` tables) |
| `.dll` | 2 | 377,344 | 0.36 MiB | Root (`binkw32.dll`, `xlive.dll`) | Verified PE32 (`x86`) |
| `.htm` | 6 | 340,883 | 0.33 MiB | Root (`readme*.htm`, etc.) | Standard HTML |
| `.ico` | 4 | 272,294 | 0.26 MiB | Root, `ICONS/` | Standard icon |
| `.h` | 27 | 125,766 | 0.12 MiB | `shaders/` | Verified (Plain-text HLSL shader headers) |
| `.vhl` | 35 | 110,929 | 0.11 MiB | `shaders/` | Verified (Plain-text HLSL vertex shaders) |
| `.phl` | 32 | 84,712 | 0.08 MiB | `shaders/` | Verified (Plain-text HLSL pixel shaders) |
| `.txt` | 5 | 73,161 | 0.07 MiB | `AutoGamePlay/`, `AutoMesh/`, etc. | Verified (Plain-text mesh/placement rules) |
| `.icns` | 1 | 61,795 | 0.06 MiB | `ICONS/` | Standard icon |
| `.png` | 1 | 58,913 | 0.06 MiB | Root (`thumb.png`) | Standard image |
| `.cat` | 1 | 49,043 | 0.05 MiB | Root (`FUEL.exe.cat`) | Security catalog |
| `.db` | 1 | 22,016 | 0.02 MiB | Windows shell thumbnail cache (`Thumbs.db`) | Standard Windows DB |
| `.iwr` | 11 | 14,076 | 0.01 MiB | `WORLD/` | Verified (Plain-text `CR2` / `DB:` world refs) |
| `<no_ext>` (`dfe`) | 1 | 12,018 | 0.01 MiB | Root (`dfe`) | Verified binary (high-entropy / obfuscated) |
| `.map` | 1 | 528 | 0.00 MiB | Root (`DftMap.map`) | Verified binary (`0x0210` header + 12B records) |
| `.cdf` | 1 | 260 | 0.00 MiB | Root (`FUEL.exe.cdf`) | Certificate definition |
| `.ini` | 1 | 104 | 0.00 MiB | Root (`xlive.ini`) | Text config |
| `.css` | 1 | 79 | 0.00 MiB | Root (`Fuel.css`) | Standard CSS |
| `.psh` | 1 | 52 | 0.00 MiB | `shaders/` | Verified (Plain-text deprecation notice) |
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
      - `DATAS/LMENU.DPC` Entries 1 & 2 (`0x082c`, `0x0869`, 61 B and 96 B, **compressed**): `comp_size=0x21` (`decomp_size=0x45`) and `comp_size=0x44` (`decomp_size=0xac`), decoded cleanly via Asobo Adaptive 30-Bit LZSS.
  - **`RTC/*.DPC` Sector 0 Variants (`_tools/inspect_other_formats.py`):**
    - `RTC/TELEPORT_HELICO.DPC` (`4,872,192` B): `v1.381.67.09`, `0x0100 = 0`, `N = 3`, constants `(272, 380, 253)`, path `...\Compil-PC\`.
    - `RTC/HUB_YELLOWS.DPC` (`3,203,072` B): older banner `v1.381.66.09`, `0x0100 = 0`, `N = 4`, constants `(272, 380, 252)`, path `...\SATANAS\`.
  - **Compression Codec — Asobo Adaptive 30-Bit LZSS (Verified 100% Exact via `_tools/asobo_lzss.py`):**
    - Verified across **3,801 / 3,801** compressed Block 0 objects (`4/4` in `DATAS/LMENU.DPC`, `1,947/1,947` in `DATAS/BIKE.DPC`, `1,850/1,850` in `DATAS/QUAD.DPC`) with exact output byte counts and zero unconsumed trailing stream bytes.
    - **Payload Format (when `comp_size != 0`):**
      - `+0x00..+0x03`: `uint32 LE decomp_size`
      - `+0x04..+0x07`: `uint32 LE comp_size` (`== 8 + len(bitstream)`)
      - `+0x08..`: sequence of 32-bit **big-endian** flag words (`flags`):
        - Low 2 bits (`mode = flags & 3`) dynamically set the bit-split for the next 30 tokens:
          - `len_bits = 2 + mode` (`2, 3, 4, or 5` bits -> max match `6, 10, 18, or 34` bytes)
          - `dist_bits = 16 - len_bits` (`14, 13, 12, or 11` bits -> sliding window up to `16 KiB, 8 KiB, 4 KiB, or 2 KiB`)
        - Top 30 bits (`bits 31..2`, MSB-first):
          - `0` -> 1-byte raw literal
          - `1` -> 2-byte back-reference `(b0, b1)`: `length = (b0 >> (8 - len_bits)) + 3`, `dist = (((b0 & ((1 << (8 - len_bits)) - 1)) << 8) | b1) + 1`.
    - **Multi-Block Layout & Streaming Pool (`_tools/dpc_inspect.py`, Verified across `LMENU`, `RTC/TELEPORT_HELICO`, `BIKE`, `QUAD`, `USA1`):**
      - Blocks `0..N-1` are packed **sequentially** starting at `0x0800`: `Block[i].offset = 0x0800 + sum_{j < i}(Block[j].aligned_size)` (with `Block[i].first_crc` matching Object 0's `object_crc` at `Block[i].offset + 0x14` in every inspected block).
      - Verified totals (`0` failures):
        - `DATAS/LMENU.DPC`: `1/1` blocks (`5/5` objects), `4/4` LZSS exact, `BlocksEnd == 0x1000` (no StreamingPool).
        - `RTC/TELEPORT_HELICO.DPC`: `3/3` blocks (`675/675` objects, `0` LZSS), `BlocksEnd == 0x4a5800` (no StreamingPool; `0x329ecce8` and `0x57b1f99e` payloads stored inline).
        - `DATAS/BIKE.DPC`: `2/2` blocks (`4,184/4,184` objects), **`2,362/2,362` LZSS exact**, `StreamingPool @ 0x006e000` (`329,613,312` B / `314.34 MiB`).
        - `WORLD/USA1.DPC`: `5/5` blocks (`25,521/25,521` objects), **`13,564/13,564` LZSS exact**, `StreamingPool @ 0x3825800` (`660,154,368` B / `629.57 MiB`).
      - **Streaming Pool Header & 28-Byte Sector Descriptors (`0x0800 + header[0x110]`):** When `BlocksEnd < file_size`, the region begins with `(u32 buf_size = 0x80000 [512 KiB], u32 sector_size = 0x800, u32 n_a, u32 n_b)` (`n_a=12544, n_b=1923` in `BIKE.DPC`; `n_a=16044, n_b=6725` in `USA1.DPC`), followed by `n_a × uint32` lookup indices (`arr_a`, sentinel `0xffffffff`) and 28-byte (`7 × uint32`) pool descriptors `(flags_or_size, -1, -1, -1, start_sector, end_sector, seq_id)` (e.g., `BIKE.DPC` `pool[1]` -> sectors `[0x1df01..0x1df2f]`, verified at `0x1df01 * 2048 = 0x0ef80800` holding a standard 24-byte-prefixed `0x329ecce8` object of `92,242` B). Pool sector spans reach exact EOF (`0x2758c * 2048 = 0x13ac6000` in `BIKE.DPC`).
      - **`0x57b1f99e` Texture Asset Format (Verified on `RTC/TELEPORT_HELICO.DPC` & `DATAS/LMENU.DPC`):**
        - `link` (32 bytes): `+0x00=object_crc`, `+0x04..+0x0B` packed width/height (`0x00200000` -> `32×32`, `0x00400000` -> `64×64`), `+0x0C=data_size` (`696` B for `32×32` full DXT1 mip chain; `2,744` B for `64×64` full DXT1 mip chain), `+0x18..+0x1F` format/mip metadata (`0e 05 04 03 0e 00` for `32×32`, `0e 06 04 03 0e 00` for `64×64`).
        - Payload: raw **DXT1 (`BC1`)** mipmapped texture blocks (`8` bytes per `4×4` block, exact mip sum down to `1×1`). **Adreno 650 note:** Snapdragon 870 Vulkan supports `VK_FORMAT_BC1_*` (`textureCompressionBC`) natively in hardware.
      - **Observed Major `class_crc` Types:** `0x57b1f99e` (DXT1/BCn textures — inline in `RTC`/`LMENU`/`USA1`, 32B stubs in `BIKE`), `0xe53ac75f` (`17.90 MiB` inline in `USA1.DPC`), `0x86b29c80` (`9.97 MiB` dec in `USA1.DPC`), `0x329ecce8` (geometry/bulk buffers — `3.28 MiB` inline in `RTC`, `92,242` B in `BIKE` pool sector `0x1df01`), `0x8362982b` (`172 B` material/color structs), `0x85d02528`, `0x52b12eb5` (node transforms), `0x52f79f96` (`V:LINK` / `V:WHEEL` / `RTC` descriptors), `0xd73b85ec`, `0xe48c96a6`, `0x73dc6a13`.
    - **Next `.DPC` Steps:** Map `arr_a` -> `pool[28B]` object linkage and `0x7f810` directory table in `BIKE.DPC`/`USA1.DPC`.

### 2.2 `.bik` Video Containers (`VIDEOS/720P/`)
- **Status:** `Verified (Phase 2)`
- **Observed Count / Size:** 22 files, 810,547,684 bytes (773.00 MiB)
- **Header Layout (observed on `VIDGMPL.bik`, `YellowStone.bik`):**
  - Magic `0x00..0x03`: `"BIKi"` (Bink Video v1).
  - `0x14..0x17`: `0x00000500` (`1280` px width), `0x18..0x1B`: `0x000002d0` (`720` px height) — native `1280×720` (16:9), relevant for `2880×1800` (16:10) pillarbox/scaling in Milestone 4B.

### 2.3 `.wav` & `.sdx` Audio Containers (`MUSIC/`, `MUSIC/DIALOG/`)
- **Status:** `Verified (Phase 2)`
- **Observed Count / Size:** `.wav`: 13 files (459.72 MiB); `.sdx`: 6 files (50.58 MiB)
- **`.wav` Header Layout (`MUSIC/freeride.wav`, `MUSIC/freerideV7marker.wav`):**
  - Standard uncompressed **RIFF/WAVE PCM** (`fmt ` size `16`, audio format `1` = PCM, `2` channels, `32000` Hz (`0x7d00`), `16` bits/sample, `data` chunk at `0x24`).
- **`.sdx` Header Layout (`_tools/sdx_inspect.py` across `MUSIC/DIALOG/01.sdx..06.sdx`):**
  - `0x00..0x03`: Magic/version (`0x03eb` [`1003`] in `01..03.sdx`; `0x03ea` [`1002`] in `04..06.sdx`).
  - `0x04..0x07`: Entry count (`8`, `260`, `268` in `01..03.sdx`; `1` in `04..06.sdx`); `0x08..0x0F` zero-filled.
  - `0x10+`: Array of 16-byte TOC records `(u32 id_crc, u32 flags, u32 offset, u32 size)`:
    - All `539` entries across all 6 files have `offset >= 0x4000`, `offset % 2048 == 0`, and `0` out-of-bounds entries.
    - `flags` encodes sample rate in the low 16 bits and `0x08` in the high byte: `0x0800ac44` (`44,100 Hz` in `01.sdx`), `0x08006d60` (`28,000 Hz` in `02..03.sdx`), `0x08005622` (`22,050 Hz` in `04..06.sdx`). Chunk audio encoding (`8`-bit PCM vs ADPCM) remains to be verified in Step 3E.

### 2.4 `.tsc` Script/Resource Files (`_tools/tsc_inspect.py`)
- **Status:** `Verified (Phase 2 & 3F)`
- **Observed Count / Size:** **231 files**, **257,619 lines**, **9,620,203 bytes (9.17 MiB)**
- **Encoding / Structure:** **100% plain-text** ASCII/UTF-8 Asobo script & parameter tables (uncompressed, unencrypted).
  - Top directives: `VehiclePP` (`56,357` entries in `Param/VehiclesParam.tsc`), `EMD_SetCheckpoint` (`19,155`), `EMD_Begin` (`5,736` mission blocks in `GameTsc/Story/`), plus `335` `CreatePage` UI screens (`GameTsc/Interface/`).
  - **UI Virtual Canvas (`1280 × 720`, `16:9`):** Full-screen UI rects (e.g., `HubChallengesDescription.tsc`, `InfoBoxGarageVehicleIsLocked.tsc`) target `0, 0, 1280, 720` (`480` vertical baselines, etc.). Runtime scaling must adapt dynamically to arbitrary aspect ratios (`16:9`, `16:10`, `4:3`, etc.); on our primary **Xiaomi Pad 6 (`2880×1800`, `16:10`)** test display, a `2.25×` width scale yields `2880×1620` (90 px top/bottom HUD margin or `16:10` 3D viewport expansion with centered `16:9` HUD).
  - `LangDef.tsc` maps `TT_NUM` / `TSC_ID` / `WAV_ID` across `ENGLISH` (`1`), `ENGLISH_UK` (`10`), `FRENCH` (`2`), `SPANISH` (`3`), `GERMAN` (`4`), and `ITALIAN` (`5`).

### 2.5 Shaders (`.vhl`, `.phl`, `.h`, `.psh`), Localization (`.pc`), Params & Configs
- **Status:** `Verified (Phase 2)`
- **Shaders (`shaders/*.vhl`, `*.phl`, `*.h`, `*.psh` — Inventory via `_tools/shader_inspect.py`):**
  - **95 files** (`10,903` lines, `321,459` B): `35` `.vhl` (`3,707` lines), `32` `.phl` (`3,029` lines), `27` `.h` (`4,166` lines), `1` `.psh` (52-byte deprecation notice).
  - **201 vertex/pixel entrypoints** (`vh_*` / `ph_*` across 67 files), led by `#include "hlsl_math.h"` (`39` refs), `"hlsl_shadow.h"` (`25`), `"sfx.h"` (`16`), `"hlsl_lighting.h"` (`15`), `"scattering.h"` (`9`).
  - **Adreno 650 Compatibility Footprint:** `half` precision already used in `48` files; `tex2D` (`27`), `register(c/s)` (`5`), `VPOS` (`4`), `texCUBE`/`tex2Dproj`/`clip` (`3` each), `tex3D` (`2`), `asm {}` blocks (`2`), `ddx/ddy` & `fixed` (`1` each). Highly amenable to SPIR-V compilation / DX9-to-Vulkan translation.
- **Localization & Input (`.pc` — 7 files via `_tools/tsc_inspect.py`):**
  - `trtext/tt01.pc`, `tt02.pc`, `tt03.pc`, `tt04.pc`, `tt05.pc`, `tt10.pc`: **100% plain-text** `FreeLanguage` tables, each holding **`3,293`** `TT <id> "<string>"` localization entries.
  - `Input/input.PC` (`5,007` B): **100% plain-text** input binding configuration.
- **Other Text Files:** `AutoMesh/*.txt` (plain-text procedural placement rules), `WORLD/*.IWR` (plain-text `CR2` / `DB:` node refs), `FUEL.exe.cfg` (296-byte XML `<Liveconfig>` with `<titleid>434D082F</titleid>`).
- **Binary Misc:** `DftMap.map` (528 B, `0x00=0x0210`, `0x04=1`, `0x08=3`, `0x0C=17`, followed by 12-byte records); `setup.cfg` (`739,944` B, binary header `0x00=0x80000003` + UTF-16LE `"FUEL"` at `0x1C`); `dfe` (`12,018` B, high-entropy binary).

### 2.6 Executable PE32 & DirectX / Win32 Imports (`_tools/inspect_pe_imports.py` & `_tools/pe_recomp_lift.py`)
- **`FUEL.exe` (`7,165,200` B):**
  - **Format:** `PE32` (`x86 / i386`, 32-bit Windows GUI), `ImageBase = 0x00400000`, `EntryPoint RVA = 0x004b476a` (`EntryVA = 0x008b476a`), `Timestamp = 0x4a1fd7c5`, 5 sections (`.text` `VA=0x00401000`, `.rdata` `VA=0x008e9000`, `.data` `VA=0x009f7000`, `.rsrc` `VA=0x00a80000`, `.reloc` `VA=0x00ae5000`), **21 imported DLLs**, `~84,857` `0xE8` direct call candidates and `1,354` `0xFF15` indirect IAT calls.
  - **Verified `.rdata` IAT Thunk Virtual Addresses (Step 7A):**
    - `DINPUT8.dll`: `DirectInput8Create@0x008e9050`; `DSOUND.dll`: `ord#1@0x008e9058`, `ord#9@0x008e905c`
    - `WINMM.dll`: `timeSetEvent@0x008e93cc`, `timeGetTime@0x008e93d0`, `timeKillEvent@0x008e93d4`
    - `XINPUT1_3.dll`: `ord#3@0x008e943c`, `ord#2@0x008e9440`; `binkw32.dll`: `_BinkOpen@8@0x008e9448`..`_BinkClose@4@0x008e9454`
    - `d3d9.dll`: `D3DPERF_BeginEvent@0x008e9488`, `Direct3DCreate9@0x008e948c`, `D3DPERF_EndEvent@0x008e9490`; `xlive.dll`: `ord#24@0x008e94dc`..
  - **DirectX Version Confirmed: Direct3D 9 (`d3d9.dll` + `d3dx9_39.dll`)**:
    - `d3d9.dll` (3 imports): `Direct3DCreate9`, `D3DPERF_BeginEvent`, `D3DPERF_EndEvent`.
    - `d3dx9_39.dll` (11 imports): `D3DXMatrixLookAtRH`, `D3DXMatrixLookAtLH`, `D3DXMatrixInverse`, `D3DXPlaneTransform`, `D3DXMatrixTranspose`, `D3DXOptimizeFaces`, `D3DXFillTexture`, `D3DXOptimizeVertices`, `D3DXCompileShaderFromFileA`, `D3DXGetShaderConstantTable`, +1 more.
  - **Multimedia / Input / Platform Imports:**
    - Video: `binkw32.dll` (15 imports: `_BinkOpen@8`, `_BinkDoFrame@4`, `_BinkCopyToBufferRect@44`, etc.; `binkw32.dll` itself is PE32 `x86` importing `USER32`, `GDI32`, `KERNEL32`, `WINMM`).
    - Audio: `DSOUND.dll` (2 ordinal imports) + `WINMM.dll` (`timeGetTime`, `timeSetEvent`, `timeKillEvent`).
    - Input: `DINPUT8.dll` (`DirectInput8Create`) + `XINPUT1_3.dll` (2 ordinal imports).
    - Live / Net / OS: `xlive.dll` (79 ordinal imports; local `xlive.dll` is PE32 `x86`, timestamp `0x52adc0ed`), `WS2_32.dll` (23), `ODBC32.dll` (13), `AVIFIL32.dll` (10), `MSVFW32.dll` (1), `KERNEL32.dll` (136), `USER32.dll` (50), `GDI32.dll` (4), `ADVAPI32.dll` (6), `SHELL32.dll` (2), `SHLWAPI.dll` (2), `ole32.dll` (4), `OLEAUT32.dll` (2), `COMCTL32.dll` (1).
- **Adreno 650 Target Implication:** Confirms **Direct3D 9** + runtime HLSL shader sources (`shaders/*.vhl`, `*.phl`, `*.h`), making a **D3D9 → Vulkan** backend (with HLSL → SPIR-V translation tuned for Adreno 650 TBDR and `2880×1800` `16:10` scaling) the cleanest path for Phase 4.

### 2.7 Vehicle Roster, Physics Parameters & Archive Grouping
- **Master Roster (`GameTsc/Story/VehiclesDef.tsc`, `1,305` lines, exported from `Fuel_LogicData.xls`):**
  - Defines **83 vehicles** across `BIKE` (`15`), `QUAD` (`13`), `TRUCK` (`13`), `BUGGY` (`12`), `MUSCLE` (`11`), `SUV` (`9`), `UNKNOWN` (`8`), `DRAGSTER` (`1`), and `HYDRO` (`1`).
  - Each vehicle is keyed by a symbolic ID (`MESH_ID_<TYPE>_<TERRAIN>_<NUM>`, e.g. `MESH_ID_MUSCLE_ROAD_6`, `MESH_ID_BIKE_OFF_5`, `MESH_ID_VEH_TEST_1..5`) and groups 6 directives:
    1. `AddVehicleInfo <mesh_id> <class> <terrain> <num> <veh_code> <tt_id> <tier> <ui_group>` (links to `trtext/tt*.pc` `TT` IDs `15000..15082`; spare placeholder slots `15083..15086` `"Vehicle87..90"` precede `15099 "END OF INDEX"`).
    2. `AddVehicleParams <mesh_id> <dyn_class> <skel_class> <pilot_skin> <wheelf_lib> <wheelr_lib> <hull_lib>` (e.g., `BIKE_OFF_5_DYN`, `BIKE_OFF_5_SKEL`, `IT_PILOT_SKIN`, `BIKE_OFF_5_WHEELF`, `BIKE_OFF_5_WHEELR`, `BIKE_OFF_5_HULL`, or `NAME_NULL`).
    3. `AddVehicleGPS <mesh_id> <gps_icon_type>` (`BUGGY`, `X4X4`, `ATV`, `MBIKE`).
    4. `AddVehicleUnlock <mesh_id> <cost> "<hub>" "<unlock_code>"` (paired with `GameTsc/Story/VehiclesUnlock.tsc`).
    5. `AddVehicleInterfaceParams <mesh_id> <7 float stats>` (UI bars in `GarageVehiclePerformanceInfos.tsc`).
    6. `AddVehicleColor <mesh_id> <R..G..B..>` (`10` livery colors per vehicle).
- **Physics & Handling Table (`Param/VehiclesParam.tsc`, `56,442` lines):**
  - Contains **83 contiguous 680-line blocks** matching the 83 `VehiclesDef.tsc` keys 1-to-1 (`83/83`).
  - Each block starts with `VehiclePP 0 "<MESH_ID>"` followed by `VehiclePP 1 .. VehiclePP 678 <value>` scalar handling/chassis/suspension/wheel parameters.
- **Class Inheritance (`clone.tsc`, `279` vehicle lines):**
  - Declares per-vehicle runtime classes via `cloneclass <VEH>_DYN IT_Dyn_Vehicle_G` and `cloneclass <VEH>_SKEL BaseAgent_G` (plus `IT_TESTCAR BaseAgent_G`).
- **Category Archives & Rig Descriptors (`GameTsc/Story/*Lib.tsc` + `DATAS/*.DPC`):**
  - Vehicles are grouped into category `.DPC` containers via `OpenBFS DATAS\<TYPE>` (`BIKE`, `QUAD`, `BUGGY`, `TRUCK`, `MUSCLE`, `SUV`, `BONUS1`, `VEH`), each loading `GAMEOBJ\<VEH>` and `CHARACTERS\LIVERY_LIBS\<VEH>` pairs.
  - Inside `DATAS/BIKE.DPC` (verified in `_extracted_samples/BIKE/` and `_tools/dpc_inspect.py`), `0x52f79f96` descriptors define rig/LOD links (`V:LINK`, `V:LINKMM`, `V:WHEEL` for `FORK_F`, `SUSP_R`, `SUSPB`, `WHEELF`, `LightF1`, `ADD1`), paired with `0x52b12eb5` transforms, `0x57b1f99e` DXT1 textures, and `0x329ecce8` geometry buffers (streamed via `StreamingPool`, e.g., `_extracted/BIKE/pool_sec_1df01_cls_329ecce8_obj_e10f84ec.bin`).
- **Cloning/Modifying vs Adding a New Slot:** Modifying or cloning an existing entry (such as one of the `5` pre-wired `MESH_ID_VEH_TEST_1..5` / `UNKNOWN` entries or an existing vehicle in `DATAS/*.DPC`) is cleaner and safer than adding a brand-new slot, as a new slot must remain synchronized across `VehiclesDef.tsc`, a 679-line `VehiclePP` block, `clone.tsc`, `trtext/tt*.pc` (`150xx`), `*Lib.tsc`, and binary `DATAS/*.DPC` `GAMEOBJ`/`LIVERY_LIBS` entries.
- **Extensibility & Physics Preservation Notes (Phase 4 Design):**
  - **Deferred Mesh/Texture Replacement:** Custom 3D model/mesh (`0x329ecce8`), rig-link (`0x52f79f96`), and texture (`0x57b1f99e`) replacement is deferred until after base loading and rendering work cleanly with original game assets. Asset/slot loaders should resolve vehicle IDs, `.DPC` entries, and `GAMEOBJ`/`LIVERY_LIBS` references dynamically (no hardcoded offsets/IDs) so entries can be cloned or swapped cleanly later.
  - **Physics Fidelity & Runtime Sensitivity:** `Param/VehiclesParam.tsc` (`VehiclePP 0..678`) and `clone.tsc` (`*_DYN` / `*_SKEL`) can be preserved verbatim for original vehicle handling, or intentionally tuned later for custom vehicles. Any physics approximations, fixed-vs-variable timestep drift, timer jitter (`WINMM` `timeGetTime`/`timeSetEvent`), or floating-point differences between x86 and ARM64 runtimes can alter vehicle handling, grip, and suspension response.
