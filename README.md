# FUEL (2009) — Reverse Engineering & Portable Android ARM64 Runtime

Clean-room, **strictly read-only** asset analysis tools, reverse-engineered format specifications, and an incremental **C11** portable runtime prototype for **FUEL (2009, PC / Asobo Studio)** — developed and benchmarked primarily on **Android ARM64 (`aarch64`)** while remaining portable across `x86_64` Linux, CI environments, and arbitrary display hardware.

> **Important Legal & Workspace Rule:** This repository contains **zero** copyrighted original game binaries, `.DPC` archives, `.bik` videos, `.sdx` soundbanks, shaders, or scripts. All original PC game files remain git-ignored and untouched; you must supply your own legal copy of FUEL at runtime (`<asset_root>`). See [`RULES.md`](RULES.md).

---

## Project Status

| Phase / Milestone | Status | Scope & Key Deliverables |
|---|---|---|
| **Phase 1** | Completed | Read-only workspace audit, `.gitignore` safety rules, Git setup |
| **Phase 2** | Completed | Header/magic-byte survey + `FUEL.exe` PE32/Direct3D 9 import analysis |
| **Phase 3 (Steps 3A–3F)** | Completed | Read-only Python inspectors/unpackers (`_tools/`) + Asobo LZSS codec |
| **Phase 4 — Milestone 4A (`entrypoint`)** | Completed | Portable C11 core library, Sector 0 `.DPC` + LZSS reader, UI scaler, CI |
| **Phase 4 — Milestone 4B (`menu`)** | Completed | D3D9 → Vulkan/GLES/Headless context, BC1 decoder, `LMENU.DPC` + HLSL/UI harness, `binkw32`/`DSOUND`/`xlive` stubs |
| **Phase 4 — Milestone 4C (`gameplay`)** | Completed | StreamingPool/`.DPC` world streaming, 3D scene pass, `VehiclesParam.tsc` / `clone.tsc` timestep-faithful loading, input shims |
| **Phase 4 — Milestone 4D (`extensibility`)** | Completed | Live Vulkan `dlopen` GPU/feature probe (`Adreno 650` verified), data-driven `swap_object`/`clone_vehicle`/`override_pp`, mesh/rig inspection |

Full milestone checklists and running engineering logs live in [`plan.md`](plan.md) and [`explanation.md`](explanation.md).

---

## Key Reverse-Engineered Findings

1. **Executable & Windows API Surface (`FUEL.exe`)**
   - 32-bit x86 PE32 GUI binary (`7,165,200` bytes) importing **21 DLLs**.
   - **Graphics:** Direct3D 9 (`d3d9.dll` + `d3dx9_39.dll`, runtime HLSL compilation via `D3DXCompileShaderFromFileA`).
   - **Media / Audio / Input / Online:** `binkw32.dll`, `DSOUND.dll`, `WINMM.dll`, `DINPUT8.dll`, `XINPUT1_3.dll`, `xlive.dll` (GFWL / offline `Profiles/xLiveLess`).
2. **Archive Containers (`.DPC` — Asobo Engine `v1.381.67.09`)**
   - `2048`-byte sector-aligned containers (`DATAS/LMENU.DPC`, `DATAS/BIKE.DPC`, `DATAS/QUAD.DPC`, `WORLD/USA1.DPC`, `RTC/*.DPC`).
   - **Compression (`Asobo Adaptive 30-Bit LZSS`):** Big-endian 32-bit flag words (30 tokens in bits `31..2`, MSB-first; low 2 bits select `len_bits = 2 + mode` and `dist_bits = 14 - mode`), verified byte-for-byte exact across tested Block 0 archives.
   - Multi-block archives follow Sector 0 blocks with `StreamingPool` chunks for world/vehicle streaming.
3. **Plain-Text Engine Assets**
   - **Shaders (`shaders/*.vhl`, `*.phl`, `*.h`):** Plain-text HLSL source (`base.vhl`, `base.phl`, `hlsl_math.h`) defining `vh_*` / `ph_*` passes.
   - **UI Scripts (`GameTsc/Interface/*.tsc`):** Built on a `1280×720` (`16:9`) virtual coordinate system (`CreatePage`, `AddMenuItemFillRect`, `AddMenuItemImage`, `AddMenuItemLabelTT`, etc.).
   - **Vehicle Parameters (`Param/VehiclesParam.tsc` + `clone.tsc`):** Indexed per-vehicle physics/suspension blocks (`VehiclePP 0..678`).
4. **Audio Containers (`.sdx`)**
   - `0x03eb` header magic, TOC entries at `0x10+`, and `2048`-byte-aligned audio payload chunks.

Detailed offsets, class CRCs, and container layouts are documented in [`FILE_FORMATS.md`](FILE_FORMATS.md).

---

## Target Hardware & Portability Design

- **Primary Test & Benchmark Device:** **Xiaomi Pad 6** (`Android ARM64 / aarch64`, Qualcomm **Snapdragon 870**, **Adreno 650** TBDR GPU, `6/8 GB LPDDR5`, `UFS 3.1`, `2880×1800` `16:10` display up to `144 Hz`).
- **No Device Lock-In ([`HARDWARE_TARGET.md`](HARDWARE_TARGET.md)):**
  - All screen scaling (`1280×720` virtual UI → dynamic viewport scale + letterbox/pillarbox offsets) adapts cleanly to `16:9`, `16:10`, `4:3`, or ultrawide displays at runtime.
  - Capability-driven graphics abstraction (`include/fuel_gfx.h`) dynamically probes Vulkan (`libvulkan.so*`) and OpenGL ES (`libGLESv3.so` / `libGLESv2.so` / `libEGL.so`), exposes TBDR / FP16 flags and a software BC1 (`DXT1`) decoder, and falls back deterministically to `headless-rgba8` offscreen rendering for CI and non-GPU environments.
  - All C11 runtime and Python tools use bounded/seek-based reads so multi-hundred-megabyte archives (`WORLD/USA1.DPC` at ~685 MiB) never exceed mobile RAM budgets.

---

## Repository Structure

```text
.
├── .github/workflows/build.yml   # x86_64 Clang & ARM64 cross-compile + qemu-aarch64 CI (with ccache)
├── CMakeLists.txt                # C11 build (-Wall -Wextra -Werror -pedantic) + CTest + ccache auto-detect
├── README.md                     # Project overview and usage
├── ARCHITECTURE.md               # Phase 4 modular architecture & incremental 4A->4B->4C->4D roadmap
├── FILE_FORMATS.md               # Reverse-engineered binary layouts (.DPC, LZSS, .sdx, PE32, HLSL, .tsc)
├── HARDWARE_TARGET.md            # Xiaomi Pad 6 baseline & cross-device portability rules
├── RULES.md                      # Workspace read-only & Git safety policies
├── plan.md                       # Master phase-by-phase engineering plan
├── explanation.md                # Chronological engineering log (every session & commit)
├── _tools/                       # Read-only Python 3 format inspectors & bounded extractors
│   ├── inspect_headers.py
│   ├── scan_containers.py
│   ├── extract_sample.py
│   ├── inspect_pe_imports.py
│   ├── inspect_other_formats.py
│   ├── asobo_lzss.py
│   ├── dpc_inspect.py
│   ├── dpc_unpack.py
│   ├── sdx_inspect.py
│   ├── shader_inspect.py
│   └── tsc_inspect.py
├── include/                      # Portable C11 public APIs
│   ├── fuel_core.h               # .DPC Sector 0 + LZSS, viewport math, Win32 path resolver, shim registry
│   ├── fuel_gfx.h                # D3D9->Vulkan/GLES/Headless graphics context, BC1 decoder, offscreen FB
│   ├── fuel_menu.h               # Block 0 .DPC loader, HLSL inspector, Interface .tsc parser, 4B stubs
│   ├── fuel_gameplay.h           # StreamingPool reader, VehiclesParam/clone loaders, 60Hz sim, 4C input shims
│   └── fuel_ext.h                # Vulkan dlopen GPU probe, override manifest, 0x329ecce8/0x52f79f96 & recomp dispatch
├── src/
│   ├── core/                     # Archive, LZSS, StreamingPool, vehicle params, overrides, shader & mesh modules
│   ├── gfx/                      # Capability probe, Vulkan GPU probe, BC1 decoder, 2D compositor & 3D scene pass
│   ├── shim/                     # Incremental Win32/runtime shims (4A + 4B + 4C + recomp dispatch registry)
│   ├── main_entrypoint.c         # Milestone 4A verification CLI
│   ├── main_menu.c               # Milestone 4B menu UI & shader harness CLI
│   ├── main_gameplay.c           # Milestone 4C world streaming & fixed-timestep gameplay CLI
│   └── main_ext.c                # Milestone 4D GPU probe, override A/B physics & mesh/rig CLI
└── tests/
    ├── test_core.c               # Core unit + DATAS/LMENU.DPC verification tests
    ├── test_menu.c               # Graphics caps, BC1, HLSL, Interface .tsc & Milestone 4B stub tests
    ├── test_gameplay.c           # StreamingPool, 83 vehicles/cloneclass, 60 vs 144Hz parity & 3D pass tests
    └── test_ext.c                # Live Vulkan probe (headless-safe), override rules, mesh/rig & thunk tests
```

---

## Building & Running Tests

### Option 1: CMake + Ninja (Recommended on Linux / macOS / CI)

```bash
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

*(Optional `aarch64` cross-compilation and `qemu-aarch64` verification are configured in [`.github/workflows/build.yml`](.github/workflows/build.yml).)*

### Option 2: Direct Clang Build (Android ARM64 Termux Host)

If `cmake` is not installed locally, compile directly with `clang` (`-std=c11 -Wall -Wextra -Werror -pedantic`):

```bash
mkdir -p build _output

clang -std=c11 -Wall -Wextra -Werror -pedantic -O2 -Iinclude \
  src/core/*.c src/gfx/*.c src/shim/*.c src/main_entrypoint.c \
  -o build/fuel_entrypoint -lm -ldl

clang -std=c11 -Wall -Wextra -Werror -pedantic -O2 -Iinclude \
  src/core/*.c src/gfx/*.c src/shim/*.c src/main_menu.c \
  -o build/fuel_menu_harness -lm -ldl

clang -std=c11 -Wall -Wextra -Werror -pedantic -O2 -Iinclude \
  src/core/*.c src/gfx/*.c src/shim/*.c src/main_gameplay.c \
  -o build/fuel_gameplay_harness -lm -ldl

clang -std=c11 -Wall -Wextra -Werror -pedantic -O2 -Iinclude \
  src/core/*.c src/gfx/*.c src/shim/*.c src/main_ext.c \
  -o build/fuel_ext_harness -lm -ldl

clang -std=c11 -Wall -Wextra -Werror -pedantic -O2 -Iinclude \
  src/core/*.c src/gfx/*.c src/shim/*.c tests/test_core.c \
  -o build/test_fuel_core -lm -ldl

clang -std=c11 -Wall -Wextra -Werror -pedantic -O2 -Iinclude \
  src/core/*.c src/gfx/*.c src/shim/*.c tests/test_menu.c \
  -o build/test_fuel_menu -lm -ldl

clang -std=c11 -Wall -Wextra -Werror -pedantic -O2 -Iinclude \
  src/core/*.c src/gfx/*.c src/shim/*.c tests/test_gameplay.c \
  -o build/test_fuel_gameplay -lm -ldl

clang -std=c11 -Wall -Wextra -Werror -pedantic -O2 -Iinclude \
  src/core/*.c src/gfx/*.c src/shim/*.c tests/test_ext.c \
  -o build/test_fuel_ext -lm -ldl
```

### Running Runtime Verification & Harnesses

Point binaries to your **read-only** PC `FUEL` directory (`<asset_root>`, e.g. `.`):

```bash
# Unit & integration tests
./build/test_fuel_core .
./build/test_fuel_menu .
./build/test_fuel_gameplay .
./build/test_fuel_ext .

# Milestone 4A: archive/LZSS & entrypoint checks
./build/fuel_entrypoint .

# Milestone 4B: 2880x1800 (16:10) headless render + PPM preview
./build/fuel_menu_harness . --width 2880 --height 1800 --backend headless --dump-ppm _output/menu_2880x1800.ppm

# Milestone 4B: runtime capability probe (auto-selects Vulkan / GLES / headless)
./build/fuel_menu_harness . --width 1920 --height 1080 --backend auto

# Milestone 4C: world/vehicle StreamingPool + fixed-timestep physics + 3D pass
./build/fuel_gameplay_harness . --width 2880 --height 1800 --res-scale 0.75 --frames 180 --backend headless --dump-ppm _output/gameplay_2880x1800.ppm
./build/fuel_gameplay_harness . --width 2880 --height 1800 --res-scale 1.0 --frames 180 --backend auto

# Milestone 4D: live Vulkan GPU capability probe, non-destructive clone/override A/B & mesh/rig stats
./build/fuel_ext_harness .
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

- [`plan.md`](plan.md) — Master engineering plan & phase exit gates
- [`ARCHITECTURE.md`](ARCHITECTURE.md) — Module separation, D3D9 → Vulkan mapping & recompilation/Ghidra strategy
- [`FILE_FORMATS.md`](FILE_FORMATS.md) — Reverse-engineered archive, LZSS, audio, shader, and script formats
- [`HARDWARE_TARGET.md`](HARDWARE_TARGET.md) — Xiaomi Pad 6 baseline & device portability requirements
- [`RULES.md`](RULES.md) — Read-only workspace and Git tracking rules
- [`explanation.md`](explanation.md) — Detailed chronological build/experiment log
