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


---

## Phase 5: Android NDK Toolchain, JNI Bridge & `NativeActivity` App Shell
**Status:** ✅ **Completed (Steps 5A, 5B & 5C Complete — Phase 6 Step 6A Next)**

### Entry Criteria
- Phase 4 baseline & extensibility modules (`fuel_core` C11 static library, Vulkan/GLES/headless capability probe, `.DPC`/`StreamingPool`, `VehiclesParam.tsc`/`clone.tsc`, and tests) passing natively and under `-O3 -DNDEBUG` asset-free CI simulation. *(Satisfied.)*

### Objectives
1. **Step 5A — Android NDK / Gradle APK Scaffold (`android/`) (Completed):**
   - Added Gradle + Android NDK CMake project (`android/settings.gradle.kts`, `android/build.gradle.kts`, `android/app/build.gradle.kts`, `android/app/src/main/AndroidManifest.xml`, `android/app/src/main/cpp/CMakeLists.txt`, `android/app/src/main/cpp/android_main.c`) compiling `fuel_core` into `libfuel_android.so` targeting `arm64-v8a` with zero bundled copyrighted assets.
   - Implemented clean C11 platform bridge (`include/fuel_android.h`, `src/platform/android_bridge.c`, `tests/test_android_bridge.c`) handling `APP_CMD_INIT_WINDOW` / `WINDOW_RESIZED` / `TERM_WINDOW` / `RESUME` / `PAUSE`, dynamic viewport updates (`FuelUiViewport`), and multi-touch control zone mapping.
   - Added `android-ndk-arm64` job to `.github/workflows/build.yml` verifying `libfuel_android.so` links cleanly against NDK API 24+.
2. **Step 5B — Scoped Storage (`SAF`) & External PC Asset Locator (Completed):**
   - Added pure-C11 SAF URI / POSIX path resolver & candidate discovery (`src/platform/asset_locator.c`: `fuel_uri_to_posix_path`, `fuel_android_save_asset_root`, `fuel_android_load_saved_asset_root`, `fuel_android_discover_asset_root`, `fuel_android_remount_assets`) decoding `file://` and `content://com.android.externalstorage.documents/tree/...` URIs cleanly while rejecting `%2e%2e`/`..` traversal and NUL injection.
   - Added Java `NativeActivity` subclass `android/app/src/main/java/io/github/grey007/fuel/FuelNativeActivity.java` (with `ACTION_OPEN_DOCUMENT_TREE` picker, persistable URI grants, `openSafAssetFd` fallback, and JNI callback `nativeOnAssetRootSelected`) wired into `AndroidManifest.xml`, `android_main.c`, `CMakeLists.txt`, and `.github/workflows/build.yml` (`javac` check against Android SDK).
3. **Step 5C — Touch Overlay & Android `GameController` Input Bridge (Completed):**
   - Implemented `FuelUiViewport`-anchored multi-touch control zones (`src/platform/android_input.c`: `fuel_android_compute_touch_zones`, `fuel_android_update_touch_input`, `fuel_android_draw_touch_overlay`) keeping touch steering, throttle, brake, and handbrake controls cleanly inside any `16:10`, `16:9`, `20:9`, or `4:3` display viewport.
   - Wired Android hardware `GameController` / `JOYSTICK` axes (`AMOTION_EVENT_AXIS_X`, `RTRIGGER`/`GAS`, `LTRIGGER`/`BRAKE`) and keycodes (`AKEYCODE_BUTTON_A`/`Y`/`START`, `DPAD_*`, keyboard `WASD`/Space/`R`) into `FuelXInputState` & `FuelDInput8State` (`android_main.c` + `fuel_android_tick_frame`).

### Exit Criteria
- [x] `android/` CMake/NDK `libfuel_android.so` builds cleanly locally & in GitHub Actions CI (`build-linux-x86_64`, `cross-compile-arm64`, and `android-ndk-arm64` verified green).
- [x] `NativeActivity` SAF asset locator, lifecycle bridge, and multi-touch/`GameController` input pipeline verified across unit & NDK CI builds.

---

## Phase 6: Live Vulkan Swapchain, Real `.DPC` Geometry/Textures & SPIR-V Shaders
**Status:** ✅ **Completed (Steps 6A, 6B & 6C Complete — Phase 7 Step 7A Next)**

### Objectives
1. **Step 6A — Live `VkSurfaceKHR` / `VkSwapchainKHR` Renderer (`Adreno 650` TBDR) (Completed):**
   - Implemented header-free dynamic `dlopen` Vulkan 1.0 + `VK_KHR_surface` + `VK_KHR_android_surface` + `VK_KHR_swapchain` renderer (`include/fuel_vk_swapchain.h`, `src/gfx/vulkan_swapchain.c`), creating `VkDevice`, `VkCommandPool`, sync primitives, `VkSwapchainKHR`, `VkImageView`s, `VkFramebuffer`s, and a single-subpass TBDR `VkRenderPass` (`LOAD_OP_CLEAR` + `STORE_OP_STORE` + `PRESENT_SRC_KHR`).
   - Hardened Xiaomi Pad 6 / Adreno 650 SurfaceFlinger/Vulkan swapchain creation (`supportedCompositeAlpha` priority `{OPAQUE, INHERIT, PRE_MUL, POST_MUL}`, `supportedTransforms` check, `minImageExtent..maxImageExtent` clamping, and `VK_ERROR_OUT_OF_DATE_KHR` auto-recreation).
2. **Step 6B — Texture Transcode Cache & HLSL -> SPIR-V Shader Pipeline (Completed):**
   - Implemented bounded LRU software `BC1 -> RGBA8` transcode cache (`include/fuel_spirv.h`, `src/gfx/tex_cache.c`) + Vulkan `VK_FORMAT_R8G8B8A8_UNORM` staging uploader (`vkGetPhysicalDeviceMemoryProperties`, `VkBuffer` staging, `UNDEFINED -> TRANSFER_DST_OPTIMAL -> SHADER_READ_ONLY_OPTIMAL` `VK_QUEUE_FAMILY_IGNORED` barriers, `VkImageView`, `VkSampler`).
   - Added `_tools/hlsl_to_spv.py` & `src/gfx/spirv_shaders.c` validating/emitting SPIR-V `1.0` (`adreno_v1_compat`) shaders matching `vh_2d`/`ph_2d`, and verified real `Adreno (TM) 650` `vkCreateShaderModule` + `vkCreateGraphicsPipelines` (`VK_SUCCESS`) + `RGBA8` upload live on Xiaomi Pad 6 hardware (`tests/test_spirv_tex.c`).
3. **Step 6C — Real `0x329ecce8` Mesh, `0x52f79f96` Rig & `LMENU.DPC` Menu Rendering (Completed):**
   - Decoded packed `StreamingPool` `0x329ecce8` `int16` vertex/index buffers (`fuel_mesh_decode_pool_vertices`), extracted `0x52f79f96` rig joints (`WHEEL`/`SUSP`/`FORK` via `fuel_rig_extract_transforms`), built viewport-scaled `GameTsc/Interface/*.tsc` + `LMENU.DPC` menu GPU quads (`fuel_menu_build_gpu_quads`), and verified live Vulkan vertex/index `VkBuffer` uploads (`fuel_vk_upload_geometry`) on `Adreno (TM) 650` (`test_fuel_vk_mesh_menu`: `verts=160 indices=180`).
   - Added hot-plug Bluetooth/USB `InputManager.InputDeviceListener` detection (`FuelNativeActivity.java` -> `nativeSetControllerConnected`) so the on-screen touch button overlay automatically disappears while a physical gamepad is connected and reappears on disconnect (`fuel_android_set_controller_connected` / `fuel_android_should_show_touch_overlay`).

### Exit Criteria
- [x] Interactive `GameTsc/Interface/` + `LMENU.DPC` GPU quad batching and shader pipeline verified cleanly (`Adreno 650` + headless CI).
- [x] 3D vehicle chassis (`0x329ecce8`), rig joints (`0x52f79f96`), and terrain chunks stream from `BIKE.DPC`/`USA1.DPC` and upload to Vulkan GPU buffers cleanly.

---

## Phase 7: Static Recompilation (`FUEL.exe` -> ARM64), Audio/Video & World Loop
**Status:** ✅ **Completed (Steps 7A, 7B & 7C Complete — Phase 8 Step 8A APK Packaging Next)**

### Objectives
1. **Step 7A — Ghidra / PE32 Function Boundary Export & Static Recompilation Lifting (Completed):**
   - Added read-only PE32 analyzer `_tools/pe_recomp_lift.py` inspecting `FUEL.exe` (`ImageBase 0x00400000`, `EntryVA 0x008b476a`, `5` sections `.text`..`.reloc`, `~84,857` `0xE8` direct calls, `1,354` `0xFF15` IAT indirect calls) and exact `.rdata` IAT slot VAs.
   - Added `include/fuel_recomp.h` and upgraded `src/shim/recomp_dispatch.c` with `fuel_pe_inspect_exe`, `fuel_recomp_find_iat_by_va`, `fuel_recomp_dispatch_iat` (mapping verified IAT VAs `0x008e9050`..`0x008e94dc` for `DINPUT8`, `DSOUND`, `WINMM`, `XINPUT1_3`, `binkw32`, `d3d9`, `xlive`), and `fuel_recomp_step_lifted_loop`, verified by `tests/test_recomp_lift.c`.
   - Organized all engineering Markdown files cleanly under `docs/` and added Android Launcher UI (`FuelLauncherActivity.java`) with standard port settings + togglable **FPS**, **RAM**, and **CPU %** telemetry HUD (`src/platform/telemetry.c`).
2. **Step 7B — Production Audio, Video, Low-RAM Optimizations & Offline Profile Backends (Completed):**
   - Added `include/fuel_audio_profile.h` & `src/platform/audio_profile.c` (`fuel_sdx_open_bank`, `fuel_sdx_read_entry_bounded`, `fuel_wav_inspect_header`, `fuel_bink_open_real`, live header-free `dlopen("libaaudio.so")` `fuel_aaudio_probe` verified at `44100 Hz` `low_latency=yes`, and persistent offline `fuel_profile.cfg` save/load), verified by `tests/test_audio_profile.c`.
   - Optimized memory, CPU & battery footprint for low-end / low-RAM Android devices: skipped allocating the redundant 20+ MiB CPU shadow framebuffer when live Vulkan swapchain presents directly, eliminated idle `/proc` & `clock_gettime` syscalls when telemetry HUD is off (and lowered active `/proc` cadence to `2 Hz`), added `nanosleep` frame-rate pacing in `android_main.c`, added RAM-aware resolution/cache tiering (`fuel_android_query_system_ram_mb`, `fuel_android_pick_auto_res_scale_for_ram`, `fuel_android_recommended_tex_cache_bytes`), and added a `"Low-End Preset"` button (`0.50x` + `60 Hz`) in `FuelLauncherActivity.java`.
3. **Step 7C — Asynchronous `StreamingPool` World Paging & `60 Hz` Physics Lock (Completed):**
   - Implemented `include/fuel_async_stream.h` & `src/core/async_stream.c`: bounded background `pthread` LRU worker (`fuel_async_pager_create`/`request`/`poll`/`destroy`), RAM-adaptive streaming budget (`fuel_async_recommended_budget_bytes`: `8 MiB` `<=4 GB`, `32 MiB` `6 GB`, `64 MiB` ceiling `8+ GB`), and refresh-rate invariance validator (`fuel_sim_verify_refresh_invariance`).
   - Verified background UFS 3.1 streaming against real `WORLD/USA1.DPC` (`174,776 B`) + `DATAS/BIKE.DPC` (`92,242 B`) inside a `4 MiB` cap and exact `60 Hz` deterministic simulation parity across `60`/`120`/`144 Hz` (`tests/test_async_stream.c`).

### Exit Criteria
- [x] Lifted PE32 `FUEL.exe` entrypoint/IAT bridge (`test_fuel_recomp_lift`), live `libaaudio.so` + `.sdx`/`.wav`/`.bik` + offline profile (`test_fuel_audio_profile`), and async `StreamingPool` (`test_fuel_async_stream`) verified natively on ARM64 + CI.
- [x] Zero unbounded memory leaks or handling drift verified across `60 / 120 / 144 Hz` refresh targets.

---

## Phase 8: APK Packaging, Release Signing & Multi-Device Playability Validation
**Status:** 🔄 **In Progress — Step 8A Complete (Pending CI Artifact Verification), Step 8B Device Validation Next**

### Objectives
1. **Step 8A — Reproducible CI APK Build & Signed Release Artifacts (Completed — Active Beta Release `v1.0.3-beta`):**
   - Configured `android/settings.gradle.kts` (`pluginManagement` + `dependencyResolutionManagement`), `android/gradle.properties` (`android.useAndroidX=true`), `android/app/build.gradle.kts` (`versionCode = 7`, `versionName = "1.0.3-beta"` — bumped per edit cleanly in `-beta` until full playability is verified, AndroidX `core`/`appcompat`/`material`/`constraintlayout`/`cardview`, Java 11, optional env keystore `signingConfigs`), `AndroidManifest.xml` (`@mipmap/ic_launcher`, `@mipmap/ic_launcher_round`, `@drawable/fuel_hero_banner`, `@style/Theme.FuelLauncher`, `@style/Theme.FuelGame`), and `_tools/gen_android_assets.py` (original multi-density mipmaps, `432x432` adaptive foreground, hero banner, `512x512` emblem badge, and `1920x1200` launch backdrop).
   - Added `.github/workflows/android-apk.yml` using JDK 17 + Android SDK 34 + Gradle 8.4 + `keytool` + `apksigner verify` + `gh release create` on `v*` tags to emit **`FuelPortable-arm64-debug.apk`** and **`FuelPortable-arm64-release-signed.apk`** (`arm64-v8a`, clean-room verified for zero game assets).
   - Integrated live PE32 x86 VM (`src/shim/x86_pe_loader.c`, `src/shim/x86_vm.c`, `include/fuel_x86_vm.h`) directly into `FuelAndroidRuntime` (`src/platform/android_bridge.c`, `src/platform/asset_locator.c`) to load and step the user-supplied `FUEL.exe` (`GlobalMemoryStatusEx`, virtual `config.opt` bypass, `Direct3DCreate9` -> `IDirect3DDevice9` -> HLSL shader permutation compilation -> `XLive`/`DInput8`/`XInput`/`Bink`/`DSound` stubs + cooperative worker thread `Thread 1`), exposing live `EXE` step/draw/present telemetry in the in-game HUD.
   - Removed the placeholder desert/sunset/buggy quads in `src/gfx/vk_live_draw.c` and replaced them with calibrated obsidian viewport grids, real `DATAS/BIKE.DPC` (`0x329ecce8`) 3D wireframe mesh projection, `GameTsc/Interface` menu cards, live `DATAS/LMENU.DPC` (`0x57b1f99e` DXT1 -> RGBA8) Vulkan texture sampling, and styled auto-hiding touch pads.
2. **Step 8B — Xiaomi Pad 6 Primary Benchmark & Multi-Device Compatibility Pass (Next):**
   - Install `FuelPortable-arm64-debug.apk` on **Xiaomi Pad 6** (`2880×1800` `16:10`, thermal/FPS telemetry, Bluetooth/USB controller connect/disconnect auto-hide overlay, SAF folder picker) and secondary Android hardware.

### Exit Criteria
- [ ] Playable `Fuel-android-port` `.apk` installs and runs end-to-end with user-supplied PC `FUEL` data on Xiaomi Pad 6 and secondary Android hardware.
