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
