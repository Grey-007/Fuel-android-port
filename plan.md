# Master Engineering Plan — FUEL (2009) Asset & Format Analysis (Android ARM64)

> **Project Goal:** Systematically reverse-engineer the file formats, archive structures, and asset/configuration layout of **FUEL (2009, PC)** strictly read-only, and build clean, modular inspection/unpacking tools and prototype integrations on **Android ARM64 (Termux)** targeting the **Xiaomi Pad 6**.
>
> **Locked Hardware Target:** See [HARDWARE_TARGET.md](HARDWARE_TARGET.md) — **Xiaomi Pad 6** (`Snapdragon 870` / `Adreno 650` GPU, `6 GB / 8 GB LPDDR5 RAM`, `UFS 3.1` storage, `11" 2880×1800` `16:10` display up to `144 Hz`). Every tool, parser, resolution/scaling choice, and prototype plan must account for Adreno 650 GPU/driver behavior, Android ARM64 memory/thermal limits, and the `2880×1800` `16:10` screen.
>
> **Strict Rule:** Never skip phases, never jump ahead, and never modify original game files. Every phase must meet its Exit Criteria before the next phase begins.

---

## Core Architectural Principles (Cross-Phase Strategy)
1. **Reuse Existing Tooling & Ghidra Analysis:** Leverage existing recompilation frameworks (such as `recomp-kit` / proven Win32 shim patterns) and **Ghidra** for static binary/function analysis (`FUEL.exe`, `binkw32.dll`, `xlive.dll`) rather than reimplementing infrastructure from scratch.
2. **DirectX Version Identification & Adreno 650 Backend Target:** Determine the exact DirectX API version and shader model used by `FUEL.exe` / `shaders/*`, then select and target a matching graphics backend suited to **Adreno 650** (TBDR Vulkan / OpenGL ES) and the **16:10 (`2880×1800`, up to `144 Hz`)** display.
3. **Build/Object Caching & CI Offload:** Use persistent build/object caching (`ccache` / incremental artifacts) and offload heavy ARM64 compilation or large Ghidra/recompilation jobs to remote **CI / GitHub Actions** when the Xiaomi Pad 6's shared 6–8 GB LPDDR5 RAM or passive thermal envelope becomes a bottleneck.
4. **Incremental Bring-Up Milestones (`entrypoint -> menu -> gameplay`):** Sequence execution milestones strictly incrementally — **`entrypoint` → `menu` → `gameplay`** — resolving missing Win32/runtime blockers one by one as actually encountered rather than implementing every Windows API upfront.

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
**Status:** ✅ **Completed** (`2026-12-10` — `.DPC`, `.bik`, `.wav`, `.sdx`, `.tsc`, `.pc`, `shaders/*`, `Param/*`, `AutoMesh/*`, `WORLD/*.IWR`, root configs, and `FUEL.exe` PE32/Direct3D 9 imports all verified and documented)

### Entry Criteria
- Phase 1 complete and committed cleanly to Git.

### Objectives (Strictly Read-Only Inspection — No Parsers/Unpackers Yet)
1. **Inspect Environment Inspection Utilities:**
   - Check availability of read-only byte/hex inspection tools (`od`, `xxd`, `hexdump`, `strings`, `file`, `dd`, or install `python` / `binutils` via Termux if needed and approved). *(Done: Python `3.14.10` and `clang 21.1.8` installed alongside `od`, `hexdump`, `dd`.)*
2. **Prioritized Archive & Binary Magic-Byte Survey:**
   - Inspect first 64–512 bytes (read-only) of representative samples across the largest and most structurally significant file types:
     - **`.DPC` archives** (`WORLD/USA1.DPC`, `DATAS/BIKE.DPC`, `RTC/*.DPC` — 150 files, 2,611.14 MiB total): check magic bytes, header version strings, endianness, chunk/block table pointers, compression signatures (e.g., zlib/LZMA/LZSS/custom).
     - **`.bik` video containers** (`VIDEOS/720P/VIDGMPL.bik` — 22 files, 773.00 MiB total): verify Bink Video header (`BIKi` / `KB2` etc.).
     - **`.wav` & `.sdx` audio files** (`MUSIC/*.wav` — 13 files, 459.72 MiB; `MUSIC/DIALOG/*.sdx` — 6 files, 50.58 MiB): check RIFF/WAVE vs custom headers or packed stream tables.
     - **`.tsc` script/config files** (`clone.tsc`, `resrce.tsc`, `GameTsc/Story/*`, `GameTsc/Interface/*` — 231 files, 9.17 MiB): determine whether plain text, tokenized, or compressed/encrypted.
     - **Shader & param files** (`shaders/*.phl`, `*.vhl`, `*.h`, `*.psh`; `Param/*`, `WORLD/` non-DPC files, `AutoMesh/`, `trtext/*.pc`, root `dfe`, `DftMap.map`, `FUEL.exe.cfg`, `setup.cfg`).
     - **Executable PE / DirectX Survey (Read-Only):** Inspect `FUEL.exe` imports/sections (and cross-reference with Ghidra) to identify the exact DirectX version, Win32 API surface, and audio/input dependencies (`xlive.dll`, `binkw32.dll`, etc.).
3. **Cross-File Header Comparison:**
   - Compare headers across multiple `.DPC` files (`WORLD/` vs `DATAS/` vs `RTC/`) to detect format variants, alignment boundaries (e.g., 2048-byte sector alignment), or encryption/compression flags.
4. **Update `FILE_FORMATS.md` & `explanation.md`:**
   - Record exact observed offsets, magic bytes, hex dumps, and verified field layouts in `FILE_FORMATS.md`.

### Exit Criteria
- [x] Header layouts and magic bytes documented for `.DPC` (across `WORLD`, `DATAS`, `RTC`), `.sdx`, `.wav`, `.bik`, `.tsc`, `.pc`, and shader/param files in `FILE_FORMATS.md`.
- [x] Compression/encoding characteristics identified (Asobo Adaptive 30-Bit LZSS verified 100% exact across 3,801 entries; `.tsc`/`.pc`/HLSL shaders verified plain-text).
- [x] All findings logged in `explanation.md` and committed to Git.

---

## Phase 3: Safe, Read-Only Unpacker & Parser Scripts (`_tools/`)
**Status:** 🔄 **In Progress — Steps 3A–3E Complete** (`_tools/scan_containers.py`, `_tools/extract_sample.py`, `_tools/asobo_lzss.py`, `_tools/dpc_inspect.py`, `_tools/sdx_inspect.py`, `_tools/dpc_unpack.py`, and `_tools/shader_inspect.py` verified; final `.tsc`/`.pc` parser & Phase 3 sign-off queued)

### Entry Criteria
- Phase 2 complete with documented header/table structures in `FILE_FORMATS.md`. *(Satisfied.)*

### Objectives
1. **Runtime Readiness:**
   - Confirm or provision clean scripting/build runtime on Android ARM64 (e.g., Python 3 and/or C/C++ via `clang` if native streaming performance is required for multi-hundred-MiB `.DPC` files). *(Done: Python `3.14.10` + Clang `21.1.8` installed.)*
2. **Create `_tools/` Architecture:**
   - Build modular, strictly read-only inspection and extraction tools inside `_tools/` (opening all inputs read-only, streaming large files in bounded memory, writing outputs only to `_extracted/` or `_output/`).
   - **Step 3A (Completed):** `_tools/scan_containers.py` — bounded-memory, seek/chunk-based container structure, 24-byte table, sector-offset, and magic-marker scanner.
   - **Step 3B (Completed):** `_tools/extract_sample.py` — bounded read-only sample extractor (`<= 3` entries, `<= 1 MiB` each into `_extracted_samples/`) with Sector 0 bounds validation and Block 0 object walking.
   - **Step 3C (Completed):** `_tools/asobo_lzss.py` — verified Asobo Adaptive 30-Bit LZSS decompressor module (`100%` exact across `3,801` Block 0 entries in `LMENU.DPC`, `BIKE.DPC`, `QUAD.DPC`).
   - **Step 3D (Completed):** `_tools/dpc_inspect.py` & `_tools/sdx_inspect.py` — multi-block `.DPC` walker/cataloger (verified `15,930` LZSS objects across `LMENU`, `RTC/TELEPORT_HELICO`, `BIKE`, `USA1` + mapped StreamingPool header) and `.sdx` TOC validator (verified all `539` entries across `01..06.sdx`).
   - **Step 3E (Completed):** `_tools/dpc_unpack.py` & `_tools/shader_inspect.py` — bounded selective `.DPC` unpacker (verified block objects, LZSS decompression, and StreamingPool sector `0x1df01` extraction into `_extracted/`) and HLSL shader feature/entrypoint analyzer (`95` files, `201` entrypoints, `48` FP16 `half` shaders, `2` `asm` blocks).
   - **Step 3F (Queued — Phase 3 Closure):**
     - `_tools/tsc_inspect.py`: read-only parser/indexer for `.tsc` scripts (`GameTsc/`, `Param/`) and `trtext/*.pc` localization tables (`16:10` UI/layout & mission asset references).
     - Full Phase 3 verification run & documentation sign-off before unlocking Phase 4.
3. **Validation & Verification:**
   - Run automated read-only verification tests against representative archives (`DATAS/`, `WORLD/`, `RTC/`) confirming offset bounds, decompression integrity, and zero writes to original game folders.
4. **Target Hardware Alignment ([HARDWARE_TARGET.md](HARDWARE_TARGET.md)):**
   - Keep memory usage strictly bounded (streaming/chunked I/O) for 6 GB / 8 GB LPDDR5 shared Android RAM.
   - Design for `aarch64` (`Python 3.14` / `Clang 21`) and `UFS 3.1` sequential/2048-byte-aligned access patterns, writing outputs only to `_extracted/` or `_output/` to control flash footprint and thermal load.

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
1. **Define Clean Module Boundaries & Reuse Existing Tooling:**
   - Separate format parsing libraries (pure data/stream readers) from CLI tools, asset indexers, and any Android ARM64 runtime/recompilation shims.
   - Reuse **Ghidra** binary analysis outputs and existing recompilation / Win32 shim tooling (`recomp-kit` patterns) rather than writing monolithic custom emulators or implementing unused Win32 APIs upfront.
2. **Graphics Backend & Hardware Alignment (Adreno 650 + `2880×1800` 16:10):**
   - Map the verified DirectX version identified in Phase 2 to a clean graphics backend for **Adreno 650** (respecting TBDR tile memory, precision qualifiers, and supported compressed texture formats).
   - Ensure UI/HUD aspect-ratio handling (`16:10`), resolution scaling (`2880×1800` native and 16:10 scaled modes), and frame-pacing choices (`60/72/120/144 Hz` divisors) respect Snapdragon 870 thermal and memory limits per [HARDWARE_TARGET.md](HARDWARE_TARGET.md).
3. **Build Caching & CI Offload:**
   - Enable compiler/object caching (`ccache` / `build/` cache dirs, ignored in `.gitignore`) for fast iterative builds, and structure ARM64 native build pipelines so heavy C/C++ or recompilation builds can be offloaded to **CI / GitHub Actions** when tablet RAM/thermals are constrained.
4. **Incremental Integration Milestones (`entrypoint -> menu -> gameplay`):**
   - **Milestone 4A — `entrypoint`:** Minimal startup, CRT/Win32 initialization, archive mount/file-I/O hooks, and logging; fix only immediate startup blockers.
   - **Milestone 4B — `menu`:** Graphics backend context + 16:10 surface bring-up, input/UI (`LMENU.DPC`, `GameTsc/Interface/`), and audio/video stubs; fix blockers incrementally.
   - **Milestone 4C — `gameplay`:** World/vehicle archive streaming (`WORLD/USA1.DPC`, `DATAS/*.DPC`), shader/render pipeline, and sustained thermal/memory tuning on Xiaomi Pad 6.
5. **Document Architecture & Benchmarks:**
   - Memory footprint, throughput on Termux ARM64, and clean API documentation.

### Exit Criteria
- [ ] Clean modular library + prototype verified on Android ARM64.
- [ ] Full architecture documentation, test logs, and final `explanation.md` entry committed.
