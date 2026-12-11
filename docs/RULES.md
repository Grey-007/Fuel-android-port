# Workspace Safety, Engineering & Git Rules

This project analyzes and builds modular tooling around a local copy of **FUEL (2009, PC)** on **Android ARM64 (Termux)**. Every session and contributor must adhere to these rules without exception.

---

## 1. Original Game File Integrity (Strict Read-Only Guarantee)
- **NEVER modify, overwrite, rename, move, or delete any original game file or directory.**
- All original assets (`*.DPC`, `*.bik`, `*.wav`, `*.sdx`, `*.tsc`, `*.exe`, `*.dll`, `Param/`, `WORLD/`, `DATAS/`, `RTC/`, `shaders/`, etc.) are strictly **read-only inputs**.
- Any scripts or tools created during Phase 3+ must open original game files strictly in read-only mode (`"rb"` / `O_RDONLY`) and write any outputs only into ignored scratch/output directories (such as `_extracted/`, `_output/`, or `_work/`).

## 2. Git Repository Hygiene
- **Never force-add or commit original game files, binaries, archives, or extracted asset dumps.**
- Only track:
  - Project Markdown documentation (`*.md`)
  - Repository configuration (`.gitignore`)
  - Read-only parsers, unpackers, and inspection scripts under `_tools/`
  - Clean modular prototype / integration source code created for this project
- Keep `.gitignore` updated before adding new asset output paths or build directories.
- Review `git status` and `git diff --cached` before every commit to confirm no unintended files are staged.

## 3. Strict Phase Adherence (`plan.md`)
- Work must follow the four phases defined in [plan.md](plan.md) sequentially:
  1. **Phase 1**: Read-only directory & file-extension inventory
  2. **Phase 2**: Binary header / magic-byte inspection of the largest data archives
  3. **Phase 3**: Safe, read-only unpacker/parser scripts in `_tools/`
  4. **Phase 4**: Modular prototype / integration architecture
- **Do not skip phases, jump ahead, or implement parsers before headers/formats are documented.**
- Each phase has explicit entry and exit criteria in `plan.md`.

## 4. Mandatory Running Log (`explanation.md`)
- **After every single prompt and action** across the entire project, append a new numbered, timestamped entry to [explanation.md](explanation.md) recording:
  - What was requested
  - Exact commands/scripts run and files created or modified
  - Key technical findings and current status
  - Next step according to `plan.md`

## 5. Binary Format Documentation (`FILE_FORMATS.md`)
- Document only **directly observed** byte offsets, magic numbers, endianness, field sizes, and sample hex dumps in [FILE_FORMATS.md](FILE_FORMATS.md).
- Clearly distinguish **verified observations** from **hypotheses/inferences**. Do not guess undocumented fields as confirmed facts.

## 6. Target Environment Constraints (Android ARM64 / Termux)
- Host architecture: `aarch64` Linux (`Android` / Termux).
- Prefer portable, dependency-light tooling (standard POSIX shell tools, Python 3, or C/C++ targeting `aarch64` when installed) with streaming/chunked I/O so multi-hundred-megabyte archives (`USA1.DPC` at ~686 MiB, `BIKE.DPC` at ~315 MiB) do not exhaust mobile RAM.

## 7. Beta Versioning & Per-Edit Release Policy
- **Stay in `-beta` until full playability:** Keep `versionName` on `<major>.<minor>.<patch>-beta` (`v1.0.1-beta`, `v1.0.2-beta`, ...) until the lifted game launches cleanly end-to-end and user hardware testing confirms playability.
- **Bump & Release Every Edit:** Increment `versionCode` and `versionName` in `android/app/build.gradle.kts`, update docs (`docs/SETUP.md`, `docs/plan.md`, `docs/explanation.md`, `README.md`), tag `v<versionName>`, and push to trigger `.github/workflows/android-apk.yml` so every edit publishes downloadable APKs on GitHub Releases.
