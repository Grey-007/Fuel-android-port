# FUEL (2009) — Reverse Engineering & Portable Android ARM64 Runtime

Clean-room, **strictly read-only** asset analysis tools, reverse-engineered format specifications, an incremental **C11** portable runtime library (`fuel_core`), and an **Android NDK / Gradle (`arm64-v8a`)** native app shell for **FUEL (2009, PC / Asobo Studio)** — developed and benchmarked primarily on **Xiaomi Pad 6 (`Snapdragon 870` / `Adreno 650`)** while remaining portable across Android devices, `x86_64` Linux, and CI.

> **Important Legal & Setup Rule:** This repository contains **zero** copyrighted original game binaries, `.DPC` archives, `.bik` videos, `.sdx` soundbanks, shaders, or scripts. All original PC game files remain git-ignored and untouched. See [`docs/SETUP.md`](docs/SETUP.md) for complete APK run & PC file setup instructions, and [`docs/RULES.md`](docs/RULES.md) for workspace safety rules.

---

## Project Status

| Phase / Milestone | Status | Scope & Key Deliverables |
|---|---|---|
| **Phases 1–3** | Completed | Read-only audit, `FUEL.exe` PE32/DX9 survey, `_tools/` Python unpackers, Asobo 30-bit LZSS |
| **Phase 4 (4A–4D)** | Completed | C11 core library, D3D9→Vulkan/GLES/Headless context, BC1 decoder, `StreamingPool`, `VehiclesParam`/`clone`, `Adreno 650` Vulkan probe, overrides |
| **Phase 5 (5A–5C)** | Completed | Android Gradle/NDK `arm64-v8a` app shell, launcher settings (`FuelLauncherActivity`), SAF locator, auto-hiding touch overlay & BT/USB gamepad support, FPS/RAM/CPU HUD |
| **Phase 6 (6A–6C)** | Completed | Adreno-hardened `VkSwapchainKHR`, bounded `BC1->RGBA8` cache + Vulkan staging uploader, SPIR-V 1.0 pipeline, `0x329ecce8`/`0x52f79f96`/`LMENU.DPC` GPU upload verified live on `Adreno 650` |
| **Phase 7 (7A–7C)** | Completed | PE32 lifter (`FUEL.exe`), `libaaudio.so` + `.sdx`/`.wav`/`.bik` + offline profile, low-RAM/CPU optimizations, and async `StreamingPool` + `60 Hz` physics lock (`test_fuel_async_stream`) |
| **Phase 8 — Step 8A** | Completed | Gradle 8.4 + `.github/workflows/android-apk.yml` + `v1.0.4-beta` GitHub Release (AndroidX/Material theme, adaptive `ic_launcher` app icons/hero banner/splash art, live `FUEL.exe` PE32/x86 VM + real `LMENU.DPC`/`BIKE.DPC`/`GameTsc` Vulkan rendering) |
| **Phase 8 — Step 8B** | Next | On-device installation & multi-device gameplay/controller/telemetry validation |

Full engineering plans and running chronological logs live in [`docs/plan.md`](docs/plan.md) and [`docs/explanation.md`](docs/explanation.md). Step-by-step installation, launcher settings & Android file setup live in [`docs/SETUP.md`](docs/SETUP.md).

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
   - **Shaders (`shaders/*.vhl`, `*.phl`, `*.h`)**, **`1280×720` UI (`GameTsc/Interface/*.tsc`)**, **Vehicles (`Param/VehiclesParam.tsc` `VehiclePP 0..678` + `clone.tsc`)**, and **`.sdx` (`0x03eb`)** soundbanks documented in [`docs/FILE_FORMATS.md`](docs/FILE_FORMATS.md).

---

## Repository Structure

```text
.
├── .github/workflows/build.yml   # x86_64 Clang + ARM64 QEMU + Android NDK arm64-v8a + javac CI
├── CMakeLists.txt                # C11 build (-Wall -Wextra -Werror -pedantic) + CTest + ccache
├── README.md                     # Project overview
├── docs/                         # All engineering docs, plans, hardware specs & chronological logs
│   ├── SETUP.md                  # How the launcher/APK runs, PC asset layout, install & troubleshooting
│   ├── ARCHITECTURE.md           # Phase 4+ modular architecture & D3D9->Vulkan strategy
│   ├── FILE_FORMATS.md           # Reverse-engineered binary layouts
│   ├── HARDWARE_TARGET.md        # Xiaomi Pad 6 baseline & cross-device portability rules
│   ├── RULES.md                  # Read-only workspace and Git tracking policies
│   ├── plan.md                   # Master Phase 1-8 engineering roadmap through playable APK
│   └── explanation.md            # Chronological engineering log (Entries #001+)
├── _tools/                       # Read-only Python 3 format inspectors, extractors & PE32 lifter
├── android/                      # Android Gradle + NDK (arm64-v8a) Launcher + NativeActivity project
│   ├── settings.gradle.kts
│   ├── build.gradle.kts
│   └── app/
│       ├── build.gradle.kts
│       └── src/main/
│           ├── AndroidManifest.xml
│           ├── java/io/github/grey007/fuel/{FuelLauncherActivity.java,FuelNativeActivity.java}
│           └── cpp/{CMakeLists.txt,android_main.c}
├── include/                      # Portable C11 APIs: fuel_core.h, fuel_gfx.h, fuel_menu.h,
│                                 # fuel_gameplay.h, fuel_ext.h, fuel_android.h, fuel_vk_swapchain.h,
│                                 # fuel_spirv.h, fuel_vk_mesh.h, fuel_recomp.h
├── src/
│   ├── core/                     # DPC, LZSS, StreamingPool, shaders, menu, VehiclePP, overrides, mesh/rig
│   ├── gfx/                      # Capability probe, Vulkan probe & swapchain, BC1 decoder, 3D scene pass
│   ├── platform/                 # Android lifecycle bridge, SAF locator, touch/gamepad input, telemetry HUD
│   ├── shim/                     # Incremental Win32 stubs + FUEL.exe PE32 recomp dispatch bridge
│   └── main_*.c                  # CLI verification harnesses (entrypoint, menu, gameplay, ext)
└── tests/                        # Unit & integration tests (asset-free CI safe + --require-assets mode)
```

---

## Quick Build & Verification

See [`docs/SETUP.md`](docs/SETUP.md) for full Android APK, ADB file push, launcher configuration, and Termux build details.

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

- [`docs/SETUP.md`](docs/SETUP.md) — End-to-end Android APK run flow, launcher settings, PC asset layout & troubleshooting
- [`docs/plan.md`](docs/plan.md) — Master engineering roadmap (Phases 1–8 through Android APK release)
- [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) — Module separation, D3D9 → Vulkan mapping & recompilation strategy
- [`docs/FILE_FORMATS.md`](docs/FILE_FORMATS.md) — Reverse-engineered `.DPC`, LZSS, `.sdx`, PE32, HLSL & `.tsc` specs
- [`docs/HARDWARE_TARGET.md`](docs/HARDWARE_TARGET.md) — Xiaomi Pad 6 baseline & cross-device portability rules
- [`docs/RULES.md`](docs/RULES.md) — Read-only workspace & Git policies
- [`docs/explanation.md`](docs/explanation.md) — Chronological engineering log
