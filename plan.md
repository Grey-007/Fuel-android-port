# Master Engineering Plan — FUEL (2009) Asset & Format Analysis (Android ARM64)

> **Project Goal:** Systematically reverse-engineer the file formats, archive structures, and asset/configuration layout of **FUEL (2009, PC)** strictly read-only, and build clean, modular inspection/unpacking tools and prototype integrations on **Android ARM64 (Termux)**.
>
> **Strict Rule:** Never skip phases, never jump ahead, and never modify original game files. Every phase must meet its Exit Criteria before the next phase begins.

---

## Phase 1: Read-Only Directory & File-Extension Inventory
**Status:** ✅ **Completed** (`2026-12-10`)

### Objectives
1. Initialize a clean Git repository and `.gitignore` protecting all original game binaries, archives, media, and configs.
2. Establish core governance docs (`plan.md`, `explanation.md`, `RULES.md`, `FILE_FORMATS.md`).
3. Perform a 100% read-only filesystem scan to catalog:
   - Full directory tree and per-directory file counts / byte totals
   - Complete file extension inventory (counts and sizes)
   - Top 10 largest files in the workspace
4. Verify available CLI/compiler tooling on the Android ARM64 host.

### Exit Criteria
- [x] `.git` initialized with `.gitignore` excluding all 575 original game files.
- [x] `plan.md`, `RULES.md`, `FILE_FORMATS.md`, and `explanation.md` created.
- [x] Full read-only directory, extension, and top-10 largest file inventory recorded.
- [x] Clean initial Git commit containing only documentation and `.gitignore`.

---

## Phase 2: Binary Header & Magic-Byte Inspection
**Status:** ⏳ **Next (Pending)**

### Entry Criteria
- Phase 1 complete and committed cleanly to Git.

### Objectives (Strictly Read-Only Inspection — No Parsers/Unpackers Yet)
1. **Inspect Environment Inspection Utilities:**
   - Check availability of read-only byte/hex inspection tools (`od`, `xxd`, `hexdump`, `strings`, `file`, `dd`, or install `python` / `binutils` via Termux if needed and approved).
2. **Prioritized Archive & Binary Magic-Byte Survey:**
   - Inspect first 64–512 bytes (read-only) of representative samples across the largest and most structurally significant file types:
     - **`.DPC` archives** (`WORLD/USA1.DPC`, `DATAS/BIKE.DPC`, `RTC/*.DPC` — 150 files, 2,611.14 MiB total): check magic bytes, header version strings, endianness, chunk/block table pointers, compression signatures (e.g., zlib/LZMA/LZSS/custom).
     - **`.bik` video containers** (`VIDEOS/720P/VIDGMPL.bik` — 22 files, 773.00 MiB total): verify Bink Video header (`BIKi` / `KB2` etc.).
     - **`.wav` & `.sdx` audio files** (`MUSIC/*.wav` — 13 files, 459.72 MiB; `MUSIC/DIALOG/*.sdx` — 6 files, 50.58 MiB): check RIFF/WAVE vs custom headers or packed stream tables.
     - **`.tsc` script/config files** (`clone.tsc`, `resrce.tsc`, `GameTsc/Story/*`, `GameTsc/Interface/*` — 231 files, 9.17 MiB): determine whether plain text, tokenized, or compressed/encrypted.
     - **Shader & param files** (`shaders/*.phl`, `*.vhl`, `*.h`, `*.psh`; `Param/*`, `WORLD/` non-DPC files, `AutoMesh/`, `trtext/*.pc`, root `dfe`, `DftMap.map`, `FUEL.exe.cfg`, `setup.cfg`).
3. **Cross-File Header Comparison:**
   - Compare headers across multiple `.DPC` files (`WORLD/` vs `DATAS/` vs `RTC/`) to detect format variants, alignment boundaries (e.g., 2048-byte sector alignment), or encryption/compression flags.
4. **Update `FILE_FORMATS.md` & `explanation.md`:**
   - Record exact observed offsets, magic bytes, hex dumps, and verified field layouts in `FILE_FORMATS.md`.

### Exit Criteria
- [ ] Header layouts and magic bytes documented for `.DPC` (across `WORLD`, `DATAS`, `RTC`), `.sdx`, `.wav`, `.bik`, `.tsc`, `.pc`, and shader/param files in `FILE_FORMATS.md`.
- [ ] Compression/encoding characteristics identified (or explicitly marked as encrypted/unknown with evidence).
- [ ] All findings logged in `explanation.md` and committed to Git.

---

## Phase 3: Safe, Read-Only Unpacker & Parser Scripts (`_tools/`)
**Status:** 🔒 **Locked (Blocked on Phase 2)**

### Entry Criteria
- Phase 2 complete with documented header/table structures in `FILE_FORMATS.md`.

### Objectives
1. **Runtime Readiness:**
   - Confirm or provision clean scripting/build runtime on Android ARM64 (e.g., Python 3 and/or C/C++ via `clang` if native streaming performance is required for multi-hundred-MiB `.DPC` files).
2. **Create `_tools/` Architecture:**
   - Build modular, strictly read-only inspection and extraction tools inside `_tools/` (opening all inputs read-only, streaming large files in bounded memory, writing outputs only to `_extracted/` or `_output/`).
   - Target tool modules (to be finalized based on Phase 2 findings):
     - `_tools/dpc_inspect.py` (or C/Python equivalent): read header, TOC/index, block metadata, and verify checksums/offsets without extracting.
     - `_tools/dpc_unpack.py`: selective or full read-only extraction into `_extracted/` with path-traversal sanitization (`..` guards).
     - `_tools/tsc_inspect` / `_tools/sdx_inspect` / `_tools/param_inspect`: parsers for configuration, text localization (`trtext/*.pc`), and audio/dialog containers.
3. **Validation & Verification:**
   - Run automated read-only verification tests against representative archives (`DATAS/`, `WORLD/`, `RTC/`) confirming offset bounds, decompression integrity, and zero writes to original game folders.

### Exit Criteria
- [ ] Modular read-only parsers/unpackers implemented in `_tools/`.
- [ ] Verified against real workspace archives with documented CLI usage and test outputs.
- [ ] No modifications to any original game file (`git status` clean except `_tools/` and `.md` docs).

---

## Phase 4: Modular Prototype & Integration Architecture (Android ARM64)
**Status:** 🔒 **Locked (Blocked on Phase 3)**

### Entry Criteria
- Phase 3 tools verified and reliable across target archive formats.

### Objectives
1. **Define Clean Module Boundaries:**
   - Separate format parsing libraries (pure data/stream readers) from CLI tools, asset indexers, and any Android ARM64 viewer/conversion prototypes.
2. **Build Prototype Components:**
   - Unified asset catalog/index builder (mapping logical asset paths across `.DPC` archives, `.tsc` scripts, and localization/shader tables).
   - ARM64-friendly streaming asset reader / converter prototypes (e.g., audio/texture/metadata inspection or conversion pipelines into standard open formats in `_output/`).
3. **Document Architecture & Benchmarks:**
   - Memory footprint, throughput on Termux ARM64, and clean API documentation.

### Exit Criteria
- [ ] Clean modular library + prototype verified on Android ARM64.
- [ ] Full architecture documentation, test logs, and final `explanation.md` entry committed.
