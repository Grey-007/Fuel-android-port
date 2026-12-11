# Setup & Installation Guide — FUEL Portable (Android ARM64 & Desktop)

This guide explains **exactly how the Android APK runs**, **how your original PC `FUEL` files must be structured**, and **step-by-step setup** from building/installing to running cleanly on Android (`arm64-v8a`, benchmarked on **Xiaomi Pad 6**) or desktop Linux.

> **Legal / Copyright Notice:** This repository contains **zero** copyrighted game files from **FUEL (2009)**. You must supply your own legal PC installation of FUEL at runtime. Never commit `.DPC`, `.exe`, `.dll`, `.bik`, `.sdx`, or proprietary `.tsc`/shader files to Git.

---

## 1. How the Android APK Runs (Architecture Overview)

1. **Zero Bundled Game Data:** The APK (`io.github.grey007.fuel`) packages only our open C11 runtime (`libfuel_android.so`) and lightweight Android Java launcher (`FuelNativeActivity`).
2. **Startup Discovery & Folder Picker (`SAF`):**
   - On launch, `FuelNativeActivity` subclasses `android.app.NativeActivity` and loads `libfuel_android.so`.
   - It checks for an existing PC `FUEL` asset folder in this priority order:
     1. Previously saved selection (`<AppExternalFiles>/fuel_asset_root.txt`)
     2. `<AppExternalFiles>/FUEL/` (`/sdcard/Android/data/io.github.grey007.fuel/files/FUEL`)
     3. `/storage/emulated/0/FUEL` (`/sdcard/FUEL`)
   - Users can also select any custom folder or SD card directory via Android's Storage Access Framework (`ACTION_OPEN_DOCUMENT_TREE` -> `requestAssetFolderPicker()`).
3. **In-Place Read-Only Streaming:**
   - The runtime **never** copies 3.82 GiB of archives into internal APK storage and **never** modifies your source files.
   - `.DPC` archives (`WORLD/USA1.DPC` ~685 MiB, `DATAS/BIKE.DPC`, `DATAS/LMENU.DPC`) are streamed read-only with bounded seek-based reads (`2048`-byte sector alignment) and decoded via Asobo Adaptive 30-Bit LZSS.
   - Display scaling adapts dynamically (`1280×720` virtual HUD scaled cleanly inside `FuelUiViewport` for `16:10`, `16:9`, `20:9`, or `4:3`), and hardware `GameController` axes/buttons merge with on-screen multi-touch controls.

---

## 2. Required PC `FUEL` Folder & File Layout

Copy your legal PC `FUEL` directory cleanly onto Android storage (for example `/storage/emulated/0/FUEL/`). Keep filenames intact (matching is case-insensitive at runtime via `fuel_resolve_asset_path`):

```text
FUEL/
├── DATAS/
│   ├── LMENU.DPC              # Required at startup probe (UI/menu container)
│   ├── BIKE.DPC               # Vehicles & rig/mesh descriptors
│   ├── QUAD.DPC
│   └── ...                    # Remaining vehicle/props .DPC files
├── WORLD/
│   └── USA1.DPC               # World StreamingPool terrain/textures (~685 MiB)
├── Param/
│   └── VehiclesParam.tsc      # Vehicle handling blocks (VehiclePP 0..678)
├── GameTsc/
│   ├── Story/
│   │   └── VehiclesDef.tsc    # Required at startup probe
│   └── Interface/             # 1280x720 menu page scripts (*.tsc)
├── shaders/
│   ├── base.vhl
│   ├── base.phl
│   ├── hlsl_math.h
│   └── hlsl_const.h
├── VIDEOS/                    # Optional .bik cutscenes (stubbed safely if absent)
├── trtext/                    # Localization tables (*.pc)
└── clone.tsc                  # Vehicle/entity cloneclass table
```

> **Tip:** Do **not** extract `.DPC` archives manually before copying onto your tablet—the runtime reads compressed `.DPC` blocks and `StreamingPool` chunks directly.

---

## 3. Current Build Availability & What Works Today

- **Available Now (Phases 1–6 Step 6A):**
  - Full Android NDK `arm64-v8a` shared library (`libfuel_android.so`), `FuelNativeActivity.java`, Gradle APK project (`android/`), SAF URI/path locator, touch + `GameController` input bridge, live Vulkan `VkSurfaceKHR`/`VkSwapchainKHR` TBDR renderer scaffold, plus desktop/Termux C11 unit tests and CLI harnesses (`fuel_entrypoint`, `fuel_menu_harness`, `fuel_gameplay_harness`, `fuel_ext_harness`).
- **Remaining Milestones Before Full Playable Commercial Game Release:**
  - `Phase 6 Steps 6B–6C`: SPIR-V compiled `.vhl`/`.phl` shader pipelines & GPU mesh/UI upload.
  - `Phase 7`: Ghidra-lifted `FUEL.exe` game logic, `AAudio`/`Oboe` sound playback, `.bik` video integration, and full world loop.
  - `Phase 8`: Automated CI signed `.apk` artifacts (`android-apk.yml`) & sustained multi-device acceptance.

---

## 4. Installing & Copying Game Files to Android

### Method A: USB Transfer (MTP)
1. Connect your Android tablet/phone (e.g. **Xiaomi Pad 6**) to your PC over USB (`File Transfer / MTP`).
2. Create a folder named `FUEL` in Internal Shared Storage (`/storage/emulated/0/FUEL`).
3. Copy `DATAS/`, `WORLD/`, `Param/`, `GameTsc/`, `shaders/`, `trtext/`, `VIDEOS/`, and `clone.tsc` into `Internal shared storage/FUEL/`.

### Method B: `adb push` (Recommended for Large Archives)
```bash
adb shell mkdir -p /sdcard/FUEL
adb push /path/to/PC/FUEL/DATAS /sdcard/FUEL/
adb push /path/to/PC/FUEL/WORLD /sdcard/FUEL/
adb push /path/to/PC/FUEL/Param /sdcard/FUEL/
adb push /path/to/PC/FUEL/GameTsc /sdcard/FUEL/
adb push /path/to/PC/FUEL/shaders /sdcard/FUEL/
adb push /path/to/PC/FUEL/trtext /sdcard/FUEL/
adb push /path/to/PC/FUEL/clone.tsc /sdcard/FUEL/
```

---

## 5. Building the Android APK & Native Binaries

### A. Build the Android APK Locally (PC with Android Studio / SDK + NDK)
Requirements: Android SDK (`compileSdk 34`), Android NDK (API 24+), JDK 17+, and Gradle 8.x (or Android Studio):

```bash
cd android
gradle assembleDebug   # Outputs android/app/build/outputs/apk/debug/app-debug.apk
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

*(Note: Android SDK/Gradle runs best on a PC or GitHub Actions CI rather than directly on a 6–8 GB RAM tablet; Termux on-device builds focus on native `aarch64` C11 harnesses and unit tests.)*

### B. Build & Verify Native Harnesses on Termux (`aarch64` Android Device)
Inside your workspace containing your legal PC `FUEL` directory:

```bash
mkdir -p build _output

clang -std=c11 -Wall -Wextra -Werror -pedantic -O3 -DNDEBUG -Iinclude \
  src/core/*.c src/gfx/*.c src/platform/*.c src/shim/*.c src/main_entrypoint.c \
  -o build/fuel_entrypoint -lm -ldl

clang -std=c11 -Wall -Wextra -Werror -pedantic -O3 -DNDEBUG -Iinclude \
  src/core/*.c src/gfx/*.c src/platform/*.c src/shim/*.c src/main_menu.c \
  -o build/fuel_menu_harness -lm -ldl

clang -std=c11 -Wall -Wextra -Werror -pedantic -O3 -DNDEBUG -Iinclude \
  src/core/*.c src/gfx/*.c src/platform/*.c src/shim/*.c src/main_gameplay.c \
  -o build/fuel_gameplay_harness -lm -ldl

clang -std=c11 -Wall -Wextra -Werror -pedantic -O3 -DNDEBUG -Iinclude \
  src/core/*.c src/gfx/*.c src/platform/*.c src/shim/*.c src/main_ext.c \
  -o build/fuel_ext_harness -lm -ldl

# Run tests requiring real FUEL files:
for t in test_core test_menu test_gameplay test_ext test_android_bridge; do
  clang -std=c11 -Wall -Wextra -Werror -pedantic -O3 -DNDEBUG -Iinclude \
    src/core/*.c src/gfx/*.c src/platform/*.c src/shim/*.c "tests/${t}.c" \
    -o "build/${t}" -lm -ldl
  ./build/"${t}" .
done
```

### C. Build with CMake + Ninja (Linux / CI)
```bash
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

---

## 6. Controls & Display Configuration

- **Touch Overlay (Auto-Hiding & Dynamically Scaled):**
  - Left pad: analog steering (`[-1.0 .. +1.0]`)
  - Bottom right: Throttle | Lower-middle right: Brake | Top right: Handbrake
  - **Automatic Controller Toggle:** Connecting any physical Bluetooth or USB game controller automatically **hides** the on-screen touch overlay buttons (`FuelNativeActivity` `InputDeviceListener` -> `nativeSetControllerConnected(true)`). Disconnecting the controller zeroes stuck sticks/triggers and makes the touch overlay **reappear** automatically.
- **Hardware Gamepad (`GameController` / Bluetooth / USB-C):**
  - Left stick `X` / D-pad: steer | `R2`/`RT`/`GAS`: throttle | `L2`/`LT`/`BRAKE`: brake
  - `A`: confirm | `B`: handbrake / back (`DInput` Space) | `X`: reset vehicle (`DInput` R) | `Y`: camera/view | `L1`/`R1`: bumpers | `Start`: pause | `Select`: map/back
  - Hardware USB keyboards (`WASD`, `Space`, `R`) work simultaneously.
- **Installing & Testing the APK (`FuelPortable-arm64-*.apk`):**
  1. Download the latest `-beta` APKs directly from [GitHub Releases](https://github.com/Grey-007/Fuel-android-port/releases) (or GitHub Actions `FuelPortable-arm64-apks` artifact).
  2. Install **`FuelPortable-arm64-debug.apk`** (or **`FuelPortable-arm64-release-signed.apk`**) onto your Xiaomi Pad 6 or Android `arm64-v8a` device via file manager or `adb install -r FuelPortable-arm64-debug.apk`.
  3. Open **FUEL Portable** (`FuelLauncherActivity` dark Material gaming dashboard with custom adaptive launcher icon, hero emblem crest & splash backdrop — responsive 2-column layout on landscape tablets, single-column on phones):
     - Left pane shows detected device screen/refresh rate, live system RAM profile, Bluetooth/USB gamepad status pill, PC `FUEL` folder selector, and **Low-End / Defaults / LAUNCH FUEL** controls.
     - Right pane groups **Graphics & Display**, **Telemetry HUD Overlay** (`FPS`, `RAM`, `CPU`), **Controls & Simulation** (Touch Overlay `Auto-Hide / Show / Hide`, Fixed Physics `60 / 120 Hz`, Deadzone slider), and **Audio** cards.
  4. In-game (`FuelNativeActivity`), tap the top-right **Settings** pill anytime to return smoothly to the launcher UI.
- **Android Port Launcher Settings (`FuelLauncherActivity` & `fuel_runtime.cfg`):**
  - On startup, the launcher presents standard port configuration persisted to `<AppExternalFiles>/fuel_runtime.cfg`:
    - **PC `FUEL` Data Folder (`ACTION_OPEN_DOCUMENT_TREE`):** Pick and validate your `FUEL` directory cleanly.
    - **Graphics Backend (`backend=auto|vulkan|gles|headless`), Resolution Scale (`res_scale=0.00|0.50|0.75|1.00`), Target Frame Rate (`target_hz=0|60|90|120|144`), and VSync (`vsync=1|0`).**
    - **Fixed Physics Tick Rate (`fixed_physics_hz=60|120`)** & **Audio (`audio=1|0`)**.
    - **Touch Overlay Mode (`overlay_mode=auto|show|hide`)** & **Controller Deadzone (`deadzone=0.05..0.35`, default `0.15`)**.
    - **Telemetry HUD Overlay Toggles:** Independent switches for **Show FPS Meter (`show_fps=1|0`)**, **Show RAM Usage (`show_ram=1|0`)** (process RSS + system RAM from `/proc/self/status` & `/proc/meminfo`), and **Show CPU Usage (`show_cpu=1|0`)** (`CLOCK_PROCESS_CPUTIME_ID` vs wall delta), rendered live in a top-left HUD pill during gameplay alongside real `FUEL.exe` VM progress (`EXE <M>M d<draws> p<presents>`) when `FUEL.exe` is present in the mounted folder.
  - By default (`res_scale=0.00` auto), the runtime adapts dynamically to RAM & screen DPI: `0.50×` on `<= 4 GB` low-RAM `>=1080p` devices (`4–8 MiB` texture cache cap), `0.75×` (`2160×1350`, `24 MiB` texture cache) on `>=1440p` tablets like the **Xiaomi Pad 6 (`2880×1800`, 16:10)**, and `1.00×` native on `<=1080p` mid/high-RAM phones. Tap **Low-End Preset** in the launcher to force `0.50×`, `60 Hz`, and `VSync On` to minimize CPU/GPU load, battery draw, and thermal throttling.
  - When live Vulkan swapchain rendering is active on device, no duplicate full-screen CPU shadow framebuffer is allocated or filled per frame, and telemetry `/proc` sampling is completely skipped unless **FPS / RAM / CPU** HUD toggles are enabled.

---

## 7. Troubleshooting

- **"Assets not mounted / missing `LMENU.DPC`":** Ensure both `DATAS/LMENU.DPC` and `GameTsc/Story/VehiclesDef.tsc` exist inside the selected `FUEL` folder (not one level deeper like `FUEL/FUEL/`).
- **Vulkan GPU says `BC=no`:** Expected on mobile Adreno GPUs (`Adreno (TM) 650` exposes `ETC2` and `ASTC`, not desktop `BCn`). The runtime automatically decodes DXT1 (`BC1`) textures in software to `RGBA8`.
- **Gradle / NDK version mismatch:** Ensure NDK `>= 24` (`android.toolchain.cmake`) and `compileSdk 34` are installed in Android Studio SDK Manager. On GitHub Actions, `build.yml` compiles both `libfuel_android.so` and `FuelNativeActivity.java` on every push.
