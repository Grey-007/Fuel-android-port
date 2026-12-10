# Engineering Log — FUEL (2009) Reverse-Engineering & Tooling

> This file is appended after **every prompt and action** throughout the project.

---

## Entry #001 — `2026-12-10T08:35:06Z` | Phase 1: Workspace Setup, Git Init & Read-Only Inventory

### 1. Requested
- Initialize a Git repository in `/data/data/com.termux/files/home/fuel_workspace/FUEL_work` with a strict `.gitignore` excluding all original game binaries, archives, and media.
- Establish `plan.md`, `explanation.md`, `RULES.md`, and `FILE_FORMATS.md`.
- Execute a **strictly read-only** Phase 1 scan: directory structure, file extension counts/sizes, and top 10 largest files—without modifying any original game files.
- Create an initial Git commit tracking only `.gitignore` and Markdown documentation.

### 2. Commands & Actions Executed
- **Workspace & environment checks (read-only):**
  - `ls -la && git status 2>&1 || true` (confirmed no existing `.git` repo and cataloged root entries).
  - `for cmd in git python python3 perl awk node clang gcc go rustc find stat du; do command -v "$cmd" ...; done; uname -a`
- **Read-only Phase 1 inventory scans:**
  - `find . -path ./.git -prune -o -type f -exec stat -c '%s|%n' {} + | awk ... | sort` (directory & extension breakdown).
  - `find . -path ./.git -prune -o -type d -print | sort` and `find . -path ./.git -prune -o -type f -exec stat -c '%s %n' {} + | sort -nr | head -n 10` (full directory tree and top 10 largest files).
- **Git initialization & configuration:**
  - `git init` (initialized repository on `master`).
  - Local `git config user.name` and `git config user.email` configured for commits in this repo.
- **Files created:**
  - `.gitignore` — ignores all original game binaries/archives/media (`.exe`, `.dll`, `.dpc`/`.DPC`, `.big`/`.BIG`, `.bik`, `.wav`, `.sdx`, etc.), all 15 original game subdirectories, original root game files, and future scratch/extracted/build outputs (`_extracted/`, `_work/`, `_output/`, `build/`).
  - `RULES.md` — strict read-only asset rules, Git hygiene rules, phase-adherence rules, and ARM64/Termux constraints.
  - `plan.md` — 4-phase master engineering plan (Phase 1 marked complete; Phase 2 queued next).
  - `FILE_FORMATS.md` — Phase 1 file-extension summary table and Phase 2 binary format placeholders.
  - `explanation.md` — this running engineering log.

### 3. Key Technical Findings & Inventory Summary
- **Host Environment:** `Linux localhost 4.19.157-perf-g240e1d0a5f52 #1 SMP PREEMPT ... aarch64 Android` (Termux).
  - Available tools verified: `git` (`2.56.1`), `awk`, `find`, `stat`, `du`.
  - Not currently installed in PATH: `python`, `python3`, `perl`, `node`, `clang`, `gcc`, `go`, `rustc`, `which`. (Tooling availability for Phase 2/3 binary inspection and parsing will be checked/addressed in Phase 2/3.)
- **Workspace Totals:** **575 files**, **4,105,389,245 bytes (3.823 GiB)** across **25 directory paths** (20 containing files directly).

#### Directory Breakdown
| Directory | Files | Bytes | Size (MiB) |
|---|---:|---:|---:|
| `.` (root) | 35 | 9,414,354 | 8.98 |
| `./AutoGamePlay` | 1 | 17 | 0.00 |
| `./AutoMesh` | 2 | 73,144 | 0.07 |
| `./DATAS` | 28 | 1,884,741,632 | 1797.43 |
| `./GameTsc` | 1 | 363 | 0.00 |
| `./GameTsc/Interface` | 191 | 814,486 | 0.78 |
| `./GameTsc/Story` | 24 | 7,620,180 | 7.27 |
| `./ICONS` | 4 | 289,003 | 0.28 |
| `./Input` | 1 | 5,007 | 0.00 |
| `./MUSIC` | 13 | 482,050,706 | 459.72 |
| `./MUSIC/DIALOG` | 6 | 53,037,956 | 50.58 |
| `./Param` | 2 | 1,068,341 | 1.02 |
| `./Profiles/Player1/Achievements` | 1 | 0 | 0.00 |
| `./Profiles/Player1/Offline` | 0 | 0 | 0.00 |
| `./Profiles/xLiveLess/Achievements` | 1 | 0 | 0.00 |
| `./RTC` | 26 | 13,697,024 | 13.06 |
| `./SetupFiles` | 9 | 1,449,016 | 1.38 |
| `./VIDEOS/720P` | 22 | 810,547,684 | 773.00 |
| `./WORLD` | 107 | 839,552,764 | 800.66 |
| `./shaders` | 95 | 321,459 | 0.31 |
| `./trtext` | 6 | 706,109 | 0.67 |

*(Intermediate parent directories with 0 direct files: `./Profiles`, `./Profiles/Player1`, `./Profiles/xLiveLess`, `./VIDEOS`.)*

#### Top 10 Largest Files
1. `719,028,224` bytes (`685.72 MiB`) — `./WORLD/USA1.DPC`
2. `330,063,872` bytes (`314.77 MiB`) — `./DATAS/BIKE.DPC`
3. `288,565,248` bytes (`275.20 MiB`) — `./DATAS/QUAD.DPC`
4. `263,133,184` bytes (`250.94 MiB`) — `./DATAS/BUGGY.DPC`
5. `260,831,232` bytes (`248.75 MiB`) — `./DATAS/TRUCK.DPC`
6. `253,919,232` bytes (`242.16 MiB`) — `./DATAS/MUSCLE.DPC`
7. `219,404,288` bytes (`209.24 MiB`) — `./DATAS/SUV.DPC`
8. `128,321,636` bytes (`122.38 MiB`) — `./VIDEOS/720P/VIDGMPL.bik`
9. `100,040,704` bytes (`95.41 MiB`) — `./DATAS/BONUS1.DPC`
10. `85,013,444` bytes (`81.08 MiB`) — `./VIDEOS/720P/YellowStone.bik`

- **Dominant Asset Formats:**
  - `.DPC` archives account for **2,611.14 MiB (~66.7% of total workspace bytes)** across `DATAS/`, `WORLD/`, and `RTC/` (150 files; note uppercase `.DPC` extension on disk).
  - `.bik` videos account for **773.00 MiB** (22 files in `VIDEOS/720P/`).
  - `.wav` + `.sdx` audio files account for **510.30 MiB** (19 files in `MUSIC/`).
  - `.tsc` files are the most numerous file type (**231 files**, 9.17 MiB).
- **Current Status:** Phase 1 complete; zero original game files modified.

### 4. Next Step (According to `plan.md`)
- **Phase 2: Binary Header & Magic-Byte Inspection** — verify available hex/byte inspection tools (`od`, `hexdump`, `xxd`, `strings`, `dd`) and perform strictly read-only header/magic-byte inspections on `.DPC` archives (`WORLD/`, `DATAS/`, `RTC/`), `.bik`, `.wav`/`.sdx`, `.tsc`, `.pc`, and shader/param files, documenting verified structures in `FILE_FORMATS.md`.

---

## Entry #002 — `2026-12-10T08:42:00Z` | Phase 2 (Step 1): Header & Magic-Byte Inspection of Top 5 Data Files

### 1. Requested
- Verify `git status` and confirm `plan.md`, `explanation.md`, and `.gitignore` are in place with large game files ignored.
- Begin Phase 2: create `_tools/inspect_headers.py` to open the 5 largest non-executable data files in read-only mode (`'rb'`) and print each file's size, first 64 bytes (hex & ASCII), and any repeating 4-byte or 8-byte header patterns.
- Run `_tools/inspect_headers.py`, document observed header bytes and container/compression patterns in `FILE_FORMATS.md`, append to `explanation.md`, and commit `FILE_FORMATS.md`, `explanation.md`, and `_tools/inspect_headers.py`.

### 2. Commands & Actions Executed
- **Git & environment verification:**
  - `git status -s && ls -l plan.md explanation.md .gitignore && command -v python3 python || true` (confirmed clean working tree and docs present; Python was not yet installed).
  - `ls -d /data/data/com.termux/files/usr/bin/*python* ...` and `apt-cache policy python` (checked Termux utilities: `od`, `hexdump`, `dd`, `pkg`, `apt` present; `python` `3.14.10-2` available).
  - `pkg install -y python` (installed Python `3.14.10-2` and toolchain dependencies on Termux `aarch64`).
- **Created:**
  - `_tools/inspect_headers.py` — read-only (`'rb'`) Python CLI script that filters out executables/libraries, selects the top N (`5`) largest non-executable files, prints size + 64-byte hex/ASCII dump, and detects aligned & unaligned repeating 4-byte and 8-byte patterns.
- **Executed read-only header scan:**
  - `python3 _tools/inspect_headers.py`
- **Updated:**
  - `FILE_FORMATS.md` — documented verified `0x00..0x3F` header layout, repeating zero-fill patterns, and 2048-byte alignment for `.DPC` archives.
  - `explanation.md` — appended Entry #002.

### 3. Key Technical Findings
- **Top 5 Non-Executable Data Files (all `.DPC` archives):**
  1. `WORLD/USA1.DPC` — `719,028,224` bytes (`685.72 MiB` = `351,088 × 2048`)
  2. `DATAS/BIKE.DPC` — `330,063,872` bytes (`314.77 MiB` = `161,164 × 2048`)
  3. `DATAS/QUAD.DPC` — `288,565,248` bytes (`275.20 MiB` = `140,901 × 2048`)
  4. `DATAS/BUGGY.DPC` — `263,133,184` bytes (`250.94 MiB` = `128,483 × 2048`)
  5. `DATAS/TRUCK.DPC` — `260,831,232` bytes (`248.75 MiB` = `127,359 × 2048`)
- **Identical 64-Byte Header Signature (`0x00..0x3F`):**
  - `0x00..0x36` (55 bytes): Unencrypted ASCII header `"v1.381.67.09 - Asobo Studio - Internal Cross Technology"`.
  - `0x37..0x3F` (9 bytes): Null terminator + `0x00` padding (`00 00 00 00 00 00 00 00 00`).
- **Repeating 4-Byte / 8-Byte Patterns (`0x00..0x3F`):**
  - Zero non-zero repeating 4-byte or 8-byte sequences found in the first 64 bytes.
  - Only the trailing zero-fill (`0x37..0x3F`) repeats (`00 00 00 00` aligned ×2 at `0x38, 0x3c`, unaligned ×6 at `0x37..0x3c`; `00..00` 8-byte unaligned ×2 at `0x37, 0x38`).
- **Container / Compression Observations:**
  - Every inspected `.DPC` size is an exact integer multiple of `2048` bytes (`0x800`), indicating 2 KiB sector alignment.
  - No compression signatures (e.g., zlib/LZO/LZMA) or TOC offsets appear within the first 64 bytes; extended header fields begin at or after `0x40`.
- **Current Status:** Phase 2 in progress; zero original game files modified.

### 4. Next Step (According to `plan.md`)
- Continue **Phase 2**: inspect extended `.DPC` header bytes (`0x40..0x800`+) across `WORLD/`, `DATAS/`, and `RTC/` (to map block counts, TOC offsets, and compression flags), and inspect representative `.bik`, `.wav`/`.sdx`, `.tsc`, `.pc`, and shader/param headers, updating `FILE_FORMATS.md` before entering Phase 3.
