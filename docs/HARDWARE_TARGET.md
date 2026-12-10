# Target Hardware Baseline & Portability Specification

> **Portability & Target Device Rule:** Treat the **Xiaomi Pad 6** (`Snapdragon 870`, `Adreno 650`, `2880×1800` `16:10`) as our **primary testing and benchmark device**, **NOT** a hard lock-in. Keep all paths, build scripts, resolution/aspect-ratio scaling, input/display handling, and runtime architecture **portable** so tooling and prototypes run cleanly across other devices and broadly supported hardware.

---

## 1. Primary Test & Benchmark Device: Xiaomi Pad 6 (Android ARM64)

| Subsystem | Specification |
|---|---|
| **Device** | Xiaomi Pad 6 (Android ARM64 / `aarch64`) |
| **SoC** | Qualcomm Snapdragon 870 (Kryo 585 octa-core ARM64) |
| **GPU** | Qualcomm Adreno 650 |
| **Memory** | 6 GB / 8 GB LPDDR5 RAM |
| **Storage** | UFS 3.1 internal flash storage |
| **Display** | 11-inch **2880 × 1800** IPS LCD (**16:10** aspect ratio), refresh rate up to **144 Hz** |

---

## 2. How This Hardware Shapes Our Architecture

### 2.1 Archive Inspection & Extraction (`_tools/` — Phase 2 & Phase 3)
- **Bounded-Memory Streaming (6 GB / 8 GB LPDDR5 Shared RAM):**
  - Individual `.DPC` archives reach up to **685.72 MiB** (`WORLD/USA1.DPC`), and total workspace assets exceed **3.82 GiB**.
  - Android shares system RAM between OS services, Termux/JVM, and GPU allocations (`Adreno 650`). Tools and parsers MUST **never** slurp entire `.DPC` files into memory; instead, use `seek()` / bounded chunk reads (e.g., 64 KiB – 4 MiB buffers) or read-only `mmap` slices where appropriate.
- **UFS 3.1 I/O & 2048-Byte Sector Alignment:**
  - `.DPC` archives observed so far are exact multiples of `2048` bytes (`0x800`). Aligned sequential reads map efficiently onto UFS 3.1 flash I/O without excessive small-read thrashing.
  - Keep unpacked scratch output (`_extracted/`, `_output/`) selective during testing to avoid unnecessary flash wear and multi-gigabyte storage bloat on mobile storage.
- **ARM64 Native & Python Performance:**
  - Termux `aarch64` now has **Python 3.14.10** and **Clang 21.1.8 / LLD** available, allowing fast prototyping in Python and native `aarch64` C/C++ acceleration for heavy decompression/checksum loops in Phase 3/4.
- **Thermal Sustainability, Build Caching & CI Offload:**
  - Snapdragon 870 is passively cooled in a tablet chassis; avoid unbounded multi-threaded busy loops during batch archive scans or large native builds.
  - Enable compiler/object caching (`ccache` / incremental object caches) for local iteration, and offload heavy ARM64 compilation or large Ghidra/recompilation workloads to **CI / GitHub Actions** when tablet RAM (6–8 GB LPDDR5) or thermal headroom is a bottleneck.

### 2.2 Rendering, Shaders, Textures & Display Constraints (Phase 4 Prototypes)
- **Adreno 650 GPU & Driver Behavior:**
  - Adreno 650 uses a **tile-based deferred renderer (TBDR)** architecture (GMEM tile memory). Once `FUEL.exe`'s exact DirectX version is verified in Phase 2, any chosen graphics backend targeting Vulkan / OpenGL ES on Adreno 650 must respect TBDR best practices: avoid unnecessary render-target loads/stores/clears mid-pass, minimize heavy full-screen multi-pass overdraw, and handle Adreno shader compiler quirks conservatively (explicit precision qualifiers in GLSL/ESSL, clean SPIR-V/GLSL translation when converting legacy PC `.vhl`/`.phl`/`.psh` shaders).
  - **Texture Compression & Memory Footprint:** PC `.DPC` textures (likely DXT/BCn or uncompressed formats—to be verified in Phase 2/3) must be evaluated against Adreno 650 hardware support (ASTC / ETC2 / BCn support via Vulkan/GLES extensions) and kept within mobile VRAM/RAM budgets.
- **16:10 `2880 × 1800` Test Display & Portable Scaling:**
  - The 2009 PC release uses a `1280×720` (`16:9`) virtual UI canvas (`GameTsc/Interface/`) alongside configurable 3D viewport/FOV parameters. All UI/viewport scaling math MUST be **aspect-ratio and resolution independent** (dynamically computing scale + safe-area/letterbox/anchor offsets from actual window dimensions at runtime rather than hardcoding `2880×1800` or `16:10`).
  - On our **Xiaomi Pad 6 primary test device (`2880×1800`, `16:10`, up to `144 Hz`)**, runtime resolution-scaling options (e.g., 100% native, 75%, or 50% scale) and configurable frame-pacing targets (60 / 72 / 120 / 144 Hz or display-queried vsync divisors) prevent thermal throttling on Adreno 650 while remaining equally valid on any `16:9`, `16:10`, `20:9`, or desktop display.

## 3. Cross-Device Portability Guarantees
- **Paths & Environment:** Never hardcode `/data/data/com.termux/...` or device-specific mount paths inside `_tools/` or runtime source code; resolve workspace/asset paths via CLI arguments, relative paths, or environment/config overrides.
- **Graphics & Texture Fallbacks:** Treat Adreno 650's native BCn (`VK_FORMAT_BC1_*` etc.) and TBDR tuning as a benchmark baseline, while keeping graphics backend queries capability-driven (`VkPhysicalDeviceFeatures` / extension checks + software BCn→RGBA8/ASTC fallback paths for GPUs lacking hardware BCn).
- **Input & Build Portability:** Abstract gamepad (XInput/Android GameController), touch, and keyboard bindings cleanly behind portable input interfaces, and keep CMake/CI build scripts cross-platform (`aarch64` Android, `x86_64` Linux/CI).
