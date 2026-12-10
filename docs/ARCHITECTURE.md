# Phase 4 Architecture — Portable Modular Runtime & Bring-Up Plan

> **Guiding Principle:** Keep all core parsers, build scripts, viewport scaling, and OS/graphics abstractions **portable across broadly supported hardware**, using the **Xiaomi Pad 6** (`Snapdragon 870`, `Adreno 650`, `2880×1800` `16:10` up to `144 Hz`) as our primary testing and benchmark device.

---

## 1. Repository & Module Boundaries

```text
_tools/                  # Phase 2/3 read-only Python CLI inspection & selective unpacking tools
include/fuel_core.h      # Portable C11 public API (DPC, LZSS, UI viewport, Milestone 4A shims)
src/core/                # Pure data/stream readers & math (no OS/GPU dependencies)
  ├── dpc_reader.c       # Sector 0 validation, multi-block offsets, Asobo 30-Bit LZSS
  └── viewport.c         # Aspect-ratio-independent 1280x720 virtual UI canvas scaler
src/shim/                # Incremental Win32 / recomp-kit runtime shims
  └── win32_entrypoint.c # Milestone 4A filesystem/timing/CRT shim surface & stage tracker
src/main_entrypoint.c    # Milestone 4A CLI bring-up harness (portable asset-root argument)
tests/test_core.c        # Standalone unit & integration verification tests
CMakeLists.txt           # Portable CMake build with automatic ccache integration
.github/workflows/       # Remote CI offload for x86_64 & aarch64 builds/tests
```

---

## 2. Recompilation & Binary Analysis Integration (`Ghidra` + `recomp-kit` Patterns)
- **Static Analysis Input (`FUEL.exe`, PE32 `x86`, `ImageBase = 0x00400000`, `EntryPoint RVA = 0x004b476a`):**
  - Use **Ghidra** on a host/CI workstation to inspect CRT startup, `OpenBFS` / `.DPC` loader routines, `VehiclePP` physics step loop, and `Direct3DCreate9` initialization rather than guessing game logic.
  - Reuse existing **`recomp-kit` / modular Win32 shim** conventions: register only the Windows DLL functions actually reached by the current bring-up milestone and resolve missing imports on demand as runtime blockers surface.
- **Verified `FUEL.exe` Import Surface (21 DLLs):**
  - **Milestone 4A (`entrypoint`):** `KERNEL32.dll` (CRT/heap/TLS/file-I/O/perf-counters), `WINMM.dll` (`timeGetTime`).
  - **Milestone 4B (`menu`):** `USER32.dll` (window/message pump), `d3d9.dll` + `d3dx9_39.dll` (D3D9 device & `D3DXCompileShaderFromFileA`), `binkw32.dll` (`VIDEOS/720P/*.bik`), `DSOUND.dll`, `DINPUT8.dll`, `xlive.dll` (offline stub).
  - **Milestone 4C (`gameplay`):** `XINPUT1_3.dll`, `WS2_32.dll` (optional LAN/offline stub), `WORLD/` + `DATAS/*.DPC` streaming pool, and accurate `QueryPerformanceCounter`/`timeGetTime` timestep pacing so `VehiclePP 0..678` physics matches original handling.

---

## 3. Portable Graphics Backend & Display Scaling (D3D9 → Vulkan)
- **Graphics API Target:** `FUEL.exe` uses **Direct3D 9** (`d3d9.dll` + `d3dx9_39.dll`) with plain-text HLSL shaders (`shaders/*.vhl`, `*.phl`, `*.h` — 95 files, 201 entrypoints, 48 already using FP16 `half`).
- **Capability-Driven Vulkan Backend (Adreno 650 Primary Benchmark):**
  - Translate HLSL shaders (`shaders/*.vhl`/`*.phl`) to SPIR-V once at build/cache time (`glslangValidator`/`dxc` + pipeline cache), inspecting the 2 `asm {}` files and 4 `VPOS` shaders specifically.
  - Query `VkPhysicalDeviceFeatures.textureCompressionBC` at runtime: use native hardware `VK_FORMAT_BC1_*` on **Adreno 650** (and desktop Vulkan), with a clean software BCn → RGBA8/ASTC decode fallback on mobile GPUs lacking BCn support.
  - Design render passes for TBDR efficiency (explicit load/store ops, minimal transient attachment stores).
- **Portable Display & Aspect-Ratio Handling:**
  - `GameTsc/Interface/*.tsc` layouts target a `1280×720` (`16:9`) virtual UI canvas (`AddMenuItemFillRect 0 0 1280 720`).
  - `fuel_compute_ui_viewport(screen_w, screen_h)` computes aspect-preserving uniform scale + centered offsets dynamically for any resolution (`16:9`, `16:10`, `4:3`, etc.). On the **Xiaomi Pad 6** (`2880×1800` `16:10`), `scale = 2.25` yields a `2880×1620` HUD (`90 px` top/bottom margin) with optional `50%` (`1440×900`) or `75%` (`2160×1350`) internal render scaling and `60/72/120/144 Hz` frame pacing.

---

## 4. Build Caching & CI Offload
- `CMakeLists.txt` automatically enables **`ccache`** when installed (`-DFUEL_USE_CCACHE=ON`).
- `.github/workflows/build.yml` offloads both native `x86_64` builds and `aarch64` cross-compilation (`qemu-aarch64` test execution) with `actions/cache` `ccache` persistence when tablet RAM/thermal headroom is limited.
