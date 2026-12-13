# M7 · Release, Public Packaging, and Maintenance Checklist

Reproducible pre-release validation guide for **Most Wanted ReLifted** (Windows 10/11 x64 + Vulkan, PAL Europe edition).

## 1. Disc-free public tests (CI / clean machine)

These tests require no ISO, credentials, or network access:

```powershell
python -B -X utf8 tools/relifted/test_m7_public.py
clang++ -std=c++20 tools/relifted/test_display.cpp -o "$env:TEMP/relifted-test-display.exe"
& "$env:TEMP/relifted-test-display.exe"
```

This automatically verifies:
1. Repository hygiene (`tools/relifted/check_repo_hygiene.py --working-tree`).
2. Hygiene unit tests (`tools/relifted/test_repo_hygiene.py`).
3. `.gitignore` exclusion policy across 20 restricted synthetic patterns (`.iso`, `.xex`, `generated/`, `.nfsp`, `.dll`, `.exe`, `saves/`, `logs/`, etc.).
4. PAL Europe address translation rules (`tools/relifted/prepare_eu_tree.py`) and multi-edition maps.
5. Launcher English-first default and all 6-language string key references (`app/src/lanzador/idioma.cpp`).
6. Atomic save manifests (FNV-1a), corruption detection, and rollback from `anterior`.
7. Absence of personal paths or forbidden signatures in `README.md` and `docs/`.
8. Display sizing, Auto resolution selection, ultrawide aspect ratio, and HUD projection checks (`tools/relifted/test_display.cpp`).

## 2. Full local tests (with your own game copy)

| Milestone | Local script | Coverage |
|---|---|---|
| **M2 (Offline)** | `tools/relifted/audit_offline_run.ps1` | 0 DNS queries, 0 TCP/UDP connections |
| **M3 (Saves & cycles)** | `tools/relifted/test_m3_cycles_and_save.ps1` | 5 startup/shutdown cycles + reload and atomic backup |
| **M4 (Regressions)** | `tools/relifted/test_m4_regressions.ps1` | #55, #50, #52, #47, #41, #46, and safe-mode recovery |
| **M5 (Local coverage)** | `tools/relifted/test_m5_coverage.ps1` | Career, in-game overlays, Quick Race, Y button (#42), audio/video, and offline check |
| **M6 (Performance)** | `tools/relifted/bench_m6_performance.ps1` | 3 runs × 720p@30, 1080p@60, and 1440p@60 in city free roam |

## 3. Public package generation (allowlist only)

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/relifted/build_public_package.ps1 -Version 0.1.0
```

- Packages **only** redistributable source code, project tools, documentation, licenses (`LICENSE`, `THIRD_PARTY_NOTICES.md`), CI workflows, and hygiene guards.
- Generates `PACKAGE_MANIFEST.json` and `SHA256SUMS.txt` inside the ZIP archive, plus an external `.sha256` checksum file.
- **Automatically unpacks and audits** the resulting archive to guarantee zero game modules (`nfsmw_*.dll`), executables (`.exe`), shader packs (`.nfsp`), generated C++, or disc assets leaked in.

## 4. Install, upgrade, restore, and uninstall lifecycle

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/relifted/test_m7_install_lifecycle.ps1
```

Validates in an isolated sandbox that:
- Active saves and atomic backups survive a manual in-place upgrade of the application folder with identical SHA-256 hashes.
- Restoring from the `anterior` backup recovers the previous state cleanly.
- Removing the application folder preserves user saves stored in `Documents\nfsmw`.

## Release criteria status toward v1.0

- [x] Clean PAL Europe build from a single local copy, with zero private game data in Git.
- [x] Setup, startup, gameplay, saving, and shutdown with **0 network traffic**, no accounts, and no telemetry.
- [x] P0/P1/P2 regressions verified (M4) plus separated menu/driving keyboard controls with in-game overlay detection (SMS, Pause, Map, Blacklist).
- [x] Public synthetic test suite, allowlist public package generator, install/upgrade lifecycle test, and GitHub Actions CI/release workflows active (M7).
- [x] Public coverage (M5), baseline performance (M6), and launcher/renderer verification docs published in English.
- [ ] Full manual campaign playthrough (Blacklist #15→#1 and credits), 2-hour endurance session, and physical hardware verification on Windows 11, AMD/Intel GPUs, 4K/ultrawide displays, wheels, and 2-player split-screen with physical controllers.
