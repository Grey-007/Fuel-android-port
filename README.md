# FUEL (2009) — Reverse Engineering & Portable Android ARM64 Runtime

Clean-room, **strictly read-only** asset analysis tools, reverse-engineered format specifications, an incremental **C11** portable runtime library (`fuel_core`), and an **Android NDK / Gradle (`arm64-v8a`)** native app shell for **FUEL (2009, PC / Asobo Studio)** — developed and benchmarked primarily on **Xiaomi Pad 6 (`Snapdragon 870` / `Adreno 650`)** while remaining portable across Android devices, `x86_64` Linux, and CI.

> **Important Legal & Setup Rule:** This repository contains **zero** copyrighted original game binaries, `.DPC` archives, `.bik` videos, `.sdx` soundbanks, shaders, or scripts. All original PC game files remain git-ignored and untouched. See [`SETUP.md`](SETUP.md) for complete APK run & PC file setup instructions, and [`RULES.md`](RULES.md) for workspace safety rules.

---

## Project Status

| Phase / Milestone | Status | Scope & Key Deliverables |
|---|---|---|
| **Phases 1–3** | Completed | Read-only audit, `FUEL.exe` PE32/DX9 survey, `_tools/` Python unpackers, Asobo 30-bit LZSS |
| **Phase 4 (4A–4D)** | Completed | C11 core library, D3D9→Vulkan/GLES/Headless context, BC1 decoder, `StreamingPool`, `VehiclesParam`/`clone`, `Adreno 650` Vulkan probe, overrides |
| **Phase 5 (5A–5C)** | Completed | Android Gradle/NDK `arm64-v8a` app shell (`FuelNativeActivity`), SAF URI/path asset locator, touch overlay & `GameController` input bridge |
| **Phase 6 — Steps 6A–6B** | Completed | Adreno-hardened `VkSwapchainKHR`, bounded `BC1->RGBA8` cache + Vulkan staging uploader, SPIR-V 1.0 pipeline verified live on `Adreno 650` |
| **Phase 6 — Step 6C** | Next | Live GPU `0x329ecce8` mesh, `0x52f79f96` rig & `LMENU.DPC` / `GameTsc/Interface/` menu rendering |
| **Phases 7–8** | Pending | Ghidra `FUEL.exe` lifting, `AAudio`/`Oboe` audio, CI signed `.apk` packaging & multi-device validation |

Full engineering plans and running chronological logs live in [`plan.md`](plan.md) and [`explanation.md`](explanation.md). Step-by-step installation & Android file setup live in [`SETUP.md`](SETUP.md).

---

## Key Reverse-Engineered Findings

1. **Executable & Windows API Surface (`FUEL.exe`)**
   - 32-bit x86 PE32 GUI binary (`7,165,200` bytes) importing **21 DLLs** (`d3d9.dll`, `d3dx9_39.dll`, `binkw32.dll`, `DSOUND.dll`, `WINMM.dll`, `DINPUT8.dll`, `XINPUT1_3.dll`, `xlive.dll`, etc.).
2. **Archive Containers (`.DPC` — Asobo Engine `v1.381.67.09`)**
   - `2048`-byte sector-aligned blocks + post-block `StreamingPool` regions (`WORLD/USA1.DPC` ~685 MiB, `DATAS/BIKE.DPC`, `DATAS/LMENU.DPC`).
   - **Compression (`Asobo Adaptive 30-Bit LZSS`):** Big-endian 32-bit flag words (30 tokens, adaptive 2–5 bit lengths / 14–11 bit distances), verified exact across tested archives.
3. **Adreno 650 Live Vulkan Probe**
   - Header-free `dlopen` Vulkan query on Xiaomi Pad 6 hardware reported `Adreno (TM) 650`, `Vulkan 1.1.128` (`vendor=0x5143`, `dev=0x6050002`, `queues=3`, **`BC=no, ETC2=yes, ASTC=yes`**) — validating our software `BC1` → `RGBA8`/ASTC fallback path.
4. **Plain-Text Engine Assets**
   - **Shaders (`shaders/*.vhl`, `*.phl`, `*.h`)**, **`1280×720` UI (`GameTsc/Interface/*.tsc`)**, **Vehicles (`Param/VehiclesParam.tsc` `VehiclePP 0..678` + `clone.tsc`)**, and **`.sdx` (`0x03eb`)** soundbanks documented in [`FILE_FORMATS.md`](FILE_FORMATS.md).

---

## Repository Structure

```text
.
├── .github/workflows/build.yml   # x86_64 Clang + ARM64 QEMU + Android NDK arm64-v8a + javac CI
├── CMakeLists.txt                # C11 build (-Wall -Wextra -Werror -pedantic) + CTest + ccache
├── SETUP.md                      # How the APK runs, PC asset directory layout, build & troubleshooting
├── README.md                     # Project overview
├── ARCHITECTURE.md               # Phase 4+ modular architecture & D3D9->Vulkan strategy
├── FILE_FORMATS.md               # Reverse-engineered binary layouts
├── HARDWARE_TARGET.md            # Xiaomi Pad 6 benchmark baseline & broad portability rules
├── RULES.md                      # Read-only workspace and Git tracking policies
├── plan.md                       # Master Phase 1-8 engineering roadmap through playable APK
├── explanation.md                # Chronological engineering log (Entries #001+)
├── _tools/                       # 11 read-only Python 3 format inspectors & bounded extractors
├── android/                      # Android Gradle + NDK (arm64-v8a) NativeActivity & SAF Java project
│   ├── settings.gradle.kts
│   ├── build.gradle.kts
│   └── app/
│       ├── build.gradle.kts
│       └── src/main/
│           ├── AndroidManifest.xml
│           ├── java/io/github/grey007/fuel/FuelNativeActivity.java
│           └── cpp/{CMakeLists.txt,android_main.c}
├── include/                      # Portable C11 APIs: fuel_core.h, fuel_gfx.h, fuel_menu.h,
│                                 # fuel_gameplay.h, fuel_ext.h, fuel_android.h, fuel_vk_swapchain.h
├── src/
│   ├── core/                     # DPC, LZSS, StreamingPool, shaders, menu, VehiclePP, overrides, mesh/rig
│   ├── gfx/                      # Capability probe, Vulkan probe & swapchain, BC1 decoder, 3D scene pass
│   ├── platform/                 # Android lifecycle bridge, SAF URI/path locator, touch & gamepad mapping
│   ├── shim/                     # Incremental Win32 stubs + recomp dispatch table
│   └── main_*.c                  # CLI verification harnesses (entrypoint, menu, gameplay, ext)
└── tests/                        # Unit & integration tests (asset-free CI safe + --require-assets mode)
```

---

## Quick Build & Verification

See [`SETUP.md`](SETUP.md) for full Android APK, ADB file push, and Termux build details.

```bash
# Portable CMake + Ninja + CTest (x86_64 Linux / CI / asset-free safe)
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure

# Strict real-asset verification (run inside your legal PC FUEL root)
./build/test_fuel_core . --require-assets
./build/test_fuel_menu . --require-assets
./build/test_fuel_gameplay . --require-assets
./build/test_fuel_ext . --require-assets
./build/test_fuel_android_bridge .
./build/test_fuel_vulkan_swapchain
./build/test_fuel_spirv_tex .
```

### Python Read-Only Inspection Tools (`_tools/`)

```bash
python3 _tools/inspect_pe_imports.py FUEL.exe
python3 _tools/dpc_inspect.py --verify-lzss --top-classes 10 DATAS/LMENU.DPC DATAS/BIKE.DPC
python3 _tools/shader_inspect.py
python3 _tools/tsc_inspect.py
```

---

## Documentation Index

- [`SETUP.md`](SETUP.md) — End-to-end Android APK run flow, PC asset layout, install steps & troubleshooting
- [`plan.md`](plan.md) — Master engineering roadmap (Phases 1–8 through Android APK release)
- [`ARCHITECTURE.md`](ARCHITECTURE.md) — Module separation, D3D9 → Vulkan mapping & recompilation strategy
- [`FILE_FORMATS.md`](FILE_FORMATS.md) — Reverse-engineered `.DPC`, LZSS, `.sdx`, PE32, HLSL & `.tsc` specs
- [`HARDWARE_TARGET.md`](HARDWARE_TARGET.md) — Xiaomi Pad 6 baseline & cross-device portability rules
- [`RULES.md`](RULES.md) — Read-only workspace & Git policies
- [`explanation.md`](explanation.md) — Chronological engineering log
