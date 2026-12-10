# Master Engineering Plan — FUEL (2009) Asset & Format Analysis (Android ARM64)

> **Project Goal:** Systematically reverse-engineer the file formats, archive structures, and asset/configuration layout of **FUEL (2009, PC)** strictly read-only, and build clean, portable, modular inspection/unpacking tools and prototype integrations on **Android ARM64** (and broadly supported hardware).
>
> **Primary Test Device & Portability Rule:** See [HARDWARE_TARGET.md](HARDWARE_TARGET.md) — **Xiaomi Pad 6** (`Snapdragon 870` / `Adreno 650`, `6/8 GB LPDDR5`, `UFS 3.1`, `2880×1800` `16:10` up to `144 Hz`) is our **primary testing and benchmark device**, **NOT** a hard lock-in. All paths, build scripts, scaling, input/display handling, and runtime architecture must remain **portable** across other devices and broadly supported hardware.
>
> **Strict Rule:** Never skip phases, never jump ahead, and never modify original game files. Every phase must meet its Exit Criteria before the next phase begins.

---

## Core Architectural Principles (Cross-Phase Strategy)
1. **Reuse Existing Tooling & Ghidra Analysis:** Leverage existing recompilation frameworks (such as `recomp-kit` / proven Win32 shim patterns) and **Ghidra** for static binary/function analysis (`FUEL.exe`, `binkw32.dll`, `xlive.dll`) rather than reimplementing infrastructure from scratch.
2. **DirectX Version Identification & Portable Graphics Backend:** Determine the exact DirectX API version and shader model used by `FUEL.exe` / `shaders/*`, then select a portable graphics backend (Vulkan / OpenGL ES with capability detection) tested on **Adreno 650** and arbitrary display aspect ratios (benchmarking on **`2880×1800` `16:10`, up to `144 Hz`**).
3. **Build/Object Caching & CI Offload:** Use persistent build/object caching (`ccache` / incremental artifacts) and offload heavy ARM64 compilation or large Ghidra/recompilation jobs to remote **CI / GitHub Actions** when mobile RAM or passive thermal headroom is a bottleneck.
4. **Incremental Bring-Up Milestones (`entrypoint -> menu -> gameplay`):** Sequence execution milestones strictly incrementally — **`entrypoint` → `menu` → `gameplay`** — resolving missing Win32/runtime blockers one by one as actually encountered rather than implementing every Windows API upfront.
5. **Broad-Device Portability:** Avoid hardcoded device paths, fixed display resolutions, or GPU-vendor-only assumptions in paths, build scripts, scaling, input, or display layers.
6. **Original Assets First & Swappable Vehicle/Physics Pipeline:** Defer custom 3D model/mesh replacement (`0x329ecce8`, `0x52f79f96` rig links, `0x57b1f99e` textures) until after base loading and rendering work cleanly with original assets; keep slot/asset tables data-driven so models can be swapped or cloned later without hardcoding, and preserve `Param/VehiclesParam.tsc` (`VehiclePP 0..678`) & `clone.tsc` as-is for authentic handling while documenting timestep/approximation sensitivity.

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
**Status:** ✅ **Completed** (`2026-12-10` — Steps 3A–3F complete; all 11 read-only inspection/unpacking scripts in `_tools/` verified against real workspace archives with zero modifications to original game files)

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
   - **Step 3F (Completed — Phase 3 Closure):** `_tools/tsc_inspect.py` — indexed all `231` `.tsc` scripts (`257,619` lines, `335` UI pages on `1280×720` virtual canvas, `5,736` missions) and `7` `.pc` files (`3,293` localization entries per `trtext/tt*.pc` + `Input/input.PC`), followed by full Phase 3 verification across `_tools/`.
3. **Validation & Verification:**
   - Run automated read-only verification tests against representative archives (`DATAS/`, `WORLD/`, `RTC/`) confirming offset bounds, decompression integrity, and zero writes to original game folders.
4. **Target Hardware Alignment ([HARDWARE_TARGET.md](HARDWARE_TARGET.md)):**
   - Keep memory usage strictly bounded (streaming/chunked I/O) for 6 GB / 8 GB LPDDR5 shared Android RAM.
   - Design for `aarch64` (`Python 3.14` / `Clang 21`) and `UFS 3.1` sequential/2048-byte-aligned access patterns, writing outputs only to `_extracted/` or `_output/` to control flash footprint and thermal load.

### Exit Criteria
- [x] Modular read-only parsers/unpackers implemented in `_tools/`.
- [x] Verified against real workspace archives with documented CLI usage and test outputs.
- [x] No modifications to any original game file (`git status` clean except `_tools/` and `.md` docs).

---

## Phase 4: Modular Prototype & Integration Architecture (Android ARM64)
**Status:** ✅ **Completed (Milestones 4A `entrypoint`, 4B `menu`, 4C `gameplay` & 4D `extensibility` Verified)** (`fuel_ext_harness`, live `dlopen` Vulkan physical device/feature probe on `Adreno (TM) 650`, data-driven vehicle clone/`VehiclePP` overrides, `0x329ecce8`/`0x52f79f96` mesh/rig diagnostics, and Ghidra-aligned Win32 thunk summary verified natively on ARM64 + CI)

### Entry Criteria
- Phase 3 tools verified and reliable across target archive formats. *(Satisfied.)*

### Objectives
1. **Define Clean Module Boundaries & Reuse Existing Tooling:**
   - Separate format parsing libraries (pure data/stream readers) from CLI tools, asset indexers, and any Android ARM64 runtime/recompilation shims.
   - Reuse **Ghidra** binary analysis outputs and existing recompilation / Win32 shim tooling (`recomp-kit` patterns) rather than writing monolithic custom emulators or implementing unused Win32 APIs upfront.
2. **Portable Graphics Backend & Display Scaling (Adreno 650 Baseline + Multi-Device Support):**
   - Map the verified DirectX 9 API (`d3d9.dll` + `d3dx9_39.dll`) to a portable graphics backend (Vulkan / OpenGL ES with runtime capability checks, BCn hardware use + fallback paths), respecting TBDR best practices benchmarked on **Adreno 650**.
   - Keep UI/HUD scaling (`1280×720` virtual canvas), 3D viewport aspect-ratio handling, resolution scaling, and frame-pacing divisors runtime-configurable for **any** screen (using `2880×1800` `16:10` up to `144 Hz` on Xiaomi Pad 6 as our primary benchmark).
3. **Build Caching & CI Offload:**
   - Enable compiler/object caching (`ccache` / `build/` cache dirs, ignored in `.gitignore`) for fast iterative builds, and structure ARM64 native build pipelines so heavy C/C++ or recompilation builds can be offloaded to **CI / GitHub Actions** when tablet RAM/thermals are constrained.
4. **Incremental Integration Milestones (`entrypoint -> menu -> gameplay`):**
   - **Milestone 4A — `entrypoint` (Completed):** Minimal startup, CRT/Win32 initialization, portable case-insensitive archive mount/file-I/O hooks, native C11 `.DPC` + Asobo LZSS reader, portable UI viewport scaler, `CMakeLists.txt` (`ccache`), and GitHub Actions CI offload (`.github/workflows/build.yml`); verified natively on `aarch64` Android (`test_fuel_core` & `fuel_entrypoint` passing in `6 ms`).
   - **Milestone 4B — `menu` (Completed):** Capability-driven D3D9 → Vulkan / GLES graphics context (`include/fuel_gfx.h`, `src/gfx/gfx_context.c`) with headless RGBA8 fallback + software BC1 (`DXT1`) decoder, portable `1280×720` virtual-canvas scaler (`src/core/tsc_menu.c`, `src/core/shader_loader.c`, `src/core/dpc_objects.c`) wired to `shaders/base.vhl`/`base.phl`, `DATAS/LMENU.DPC`, and `GameTsc/Interface/*.tsc`, plus minimal `binkw32`/`DSOUND`/`xlive` stubs (`src/shim/win32_menu_stubs.c`); verified natively on `aarch64` (`test_fuel_menu`, `fuel_menu_harness` at `2880×1800` headless & `1920×1080` `vulkan` auto-probe).
   - **Milestone 4C — `gameplay` (Completed):** Bounded `StreamingPool` streaming (`src/core/streaming_pool.c`) verified against `WORLD/USA1.DPC` (`off=0x3825800`, streaming LZSS-compressed `0x57b1f99e` world textures) & `DATAS/BIKE.DPC` (`off=0x6e000`, `0x329ecce8` pool buffers), original vehicle parameter & clone loaders (`Param/VehiclesParam.tsc` `83` vehicles `VehiclePP 0..678` + `clone.tsc` `1,455` `cloneclass` rules) with `60 Hz` fixed-timestep physics (`src/core/vehicle_param.c`, parity verified between `60 Hz` and `144 Hz` frames), `DINPUT8`/`XINPUT1_3`/`WINMM` input/timer shims (`src/shim/win32_gameplay_stubs.c`), and perspective 3D preview pass (`src/gfx/scene_3d.c`) with configurable resolution scaling (`res_scale=0.75`/`1.0`, `86 ms` / `104 ms` for 180 frames at `2880×1800`).
   - **Milestone 4D — `extensibility` (Completed):** Live header-free Vulkan `dlopen` physical device & feature probe (`src/gfx/vulkan_probe.c` — confirmed `Adreno (TM) 650` `Vulkan 1.1.128`, `vendor=0x5143`, `dev=0x6050002`, `BC=no`, `ETC2=yes`, `ASTC=yes` with safe headless CI fallback), non-destructive data-driven override manifest (`src/core/asset_override.c` supporting `swap_object`, `clone_vehicle`, and `override_pp`), `0x329ecce8`/`0x52f79f96` mesh/rig diagnostics (`src/core/mesh_inspect.c`), and Ghidra-aligned Win32 thunk readiness lookup (`src/shim/recomp_dispatch.c`); verified with `test_fuel_ext` & `fuel_ext_harness`.
5. **Document Architecture & Benchmarks:**
   - Memory footprint, throughput on Termux ARM64, and clean API documentation.

### Exit Criteria
- [x] Clean modular library + Milestone 4A `entrypoint` prototype verified on Android ARM64.
- [x] Milestone 4B `menu` graphics context abstraction, HLSL/DPC/Interface menu harness, and `binkw32`/`DSOUND`/`xlive` stubs verified on Android ARM64.
- [x] Milestone 4C `gameplay` runtime bring-up, benchmarks, and final `explanation.md` entry committed.
- [x] Milestone 4D `extensibility` live Vulkan GPU feature query, non-destructive override system, and mesh/rig diagnostics verified on Android ARM64.
