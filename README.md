<div align="center">

<img alt="Need for Speed: Most Wanted" src="docs/screenshots/nfs-mw-logo.png" width="440">

<br>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="app/resources/arte/relifted-logo-blanco.png">
  <source media="(prefers-color-scheme: light)" srcset="app/resources/arte/relifted-logo-negro.png">
  <img alt="Most Wanted ReLifted" src="app/resources/arte/relifted-logo-blanco.png" width="64">
</picture>

# Most Wanted ReLifted

**Native Windows x64 static recompilation of Need for Speed: Most Wanted (2005, Xbox 360)**  
*Native Vulkan 1.1 renderer · Uncapped FPS (250–700 FPS) · SDL3 input & audio · FFmpeg cutscenes · 100% Offline*

[![Windows x64](https://img.shields.io/badge/Platform-Windows%2010%2F11%20x64-0078D6?style=for-the-badge&logo=windows)](https://github.com/ReLifted/MostWanted-recomp/releases/latest)
[![Vulkan 1.1](https://img.shields.io/badge/Renderer-Native%20Vulkan%201.1-AC162C?style=for-the-badge&logo=vulkan)](docs/m6-performance-matrix.md)
[![Offline](https://img.shields.io/badge/Mode-100%25%20Offline-2EA043?style=for-the-badge)](#)
[![License: GPL-3.0](https://img.shields.io/badge/License-GPL--3.0-FFA453?style=for-the-badge)](LICENSE)

[Screenshots](#screenshots) · [Performance](#performance--benchmarks) · [Getting Started](#getting-started) · [Launcher & Controls](#launcher-controls--overlays) · [Editions](#editions-and-experimental-features) · [Building](docs/windows-build.md)

</div>

---

**Most Wanted ReLifted** translates the original Xbox 360 PowerPC executable from your own copy of *Need for Speed: Most Wanted (2005)* into native x64 C++ ahead of time—**not an emulator**. It runs natively on Windows 10 and 11 with a custom Vulkan 1.1 renderer, SDL3 input/audio, FFmpeg WMV3 video decoding, and an integrated multi-language launcher.

> [!IMPORTANT]
> **Offline gameplay:** Once setup is complete, the game runs locally without an account. Online catalog downloads are optional. This repository contains source code only—supply your own compatible Xbox 360 disc image (`.iso`) or extracted folder containing `default.xex`. Keep game data, generated source, shader libraries, binaries, and saves outside Git.

---

## Screenshots

Captured in-game at **1920 × 1080** with native Vulkan 1.1 and uncapped FPS (`F3` performance HUD visible in the top-left corner):

| Free Roam — Overcast (335.3 FPS · 2.98 ms) | Heat x4 Police Pursuit (353.3 FPS · 2.83 ms) |
| :---: | :---: |
| ![Free Roam Driving](docs/screenshots/free-roam.jpg) | ![Heat 4 Pursuit](docs/screenshots/pursuit-highway.jpg) |

| Safe House Menu (547.1 FPS · 1.83 ms) |
| :---: |
| <img src="docs/screenshots/safehouse-menu.jpg" alt="Safe House Menu at 547.1 FPS" width="640"> |

---

## Performance & Benchmarks

Measured on **Windows 10 x64**, **AMD Ryzen 7 5800X (8 cores)**, **NVIDIA GeForce RTX 4060 Ti**, **Xbox 360 PAL Europe (`eu`)**, native Vulkan 1.1 with warm shader cache:

### Uncapped FPS (Unlimited frame limit — default PC preset, 1920 × 1080)

| Scenario | Min FPS | Average FPS | Peak FPS | Avg. Frame Time | Speedup vs. Xbox 360 (30 FPS) |
| --- | ---: | ---: | ---: | ---: | ---: |
| **Menus / Safe House** | 480 FPS | **580 FPS** | 700 FPS | ~1.7 ms | **19.3x** |
| **Low-density areas (free roam)** | 300 FPS | **340 FPS** | 420 FPS | ~2.9 ms | **11.3x** |
| **High-speed driving** | 250 FPS | **330 FPS** | 380 FPS | ~3.0 ms | **11.0x** |
| **Free-roam driving (rain)** | — | **~300 FPS** | — | ~3.3 ms | **10.0x** |
| **High-density areas** | 260 FPS | **290 FPS** | 350 FPS | ~3.4 ms | **9.7x** |
| **Active race (AI opponents)** | — | **~250 FPS** | — | ~4.0 ms | **8.3x** |

### Locked 60 FPS Stability & Memory Footprint

| Resolution & Cap | Median FPS | Median Frame Time | Worst Steady Frame | Median GPU Time | Peak RAM | Startup to Menu |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| **1280 × 720 @ 30 FPS** | **30.0** | 33.33 ms | 34.7 ms (`0` > 40 ms) | 5.02 ms | 1.56 GB | ~2.1 s |
| **1920 × 1080 @ 60 FPS** | **60.0** | 16.67 ms | 18.2 ms (`0` > 40 ms) | 4.70 ms | 1.56 GB | ~2.1 s |
| **2560 × 1440 @ 60 FPS** | **60.0** | 16.67 ms | 18.2 ms (`0` > 40 ms) | 4.84 ms | 1.59 GB | ~2.2 s |

<div align="center">
  <img src="docs/screenshots/performance-chart.svg" alt="Most Wanted ReLifted Uncapped FPS Performance Chart" width="820">
</div>

See [docs/m6-performance-matrix.md](docs/m6-performance-matrix.md) and [docs/relifted-verification.md](docs/relifted-verification.md) for full methodology, frame pacing, and city-entry upload benchmarks.

---

## Key Features

| Feature | Details |
| --- | --- |
| **Native Performance** | Ahead-of-time PowerPC-to-C++ recompilation with native Vulkan 1.1 rendering; **Unlimited FPS** enabled by default (250–420 FPS in gameplay, 480–700 FPS in menus on mid-range hardware). |
| **Modern Display Support** | Auto native resolution, 1080p/1440p/4K rendering, MSAA, fullscreen/borderless/windowed live switching, custom FOV, 21:9 & 32:9 ultrawide driving, and 8 real-time color grading sliders. |
| **Shared ReLifted Launcher** | Open Most Wanted from the same library as other ReLifted games, configure display settings, select a save slot and manage artwork. |
| **Original game launcher (6 languages)** | Configure graphics, keyboard/gamepad/wheel mappings, audio devices, save profiles, cheats, and diagnostics before launching—in English, Spanish, Portuguese, German, Italian, or French. |
| **Xbox 360 Achievements** | Dedicated **Achievements** tab in the launcher and in-game **`F7`** overlay with official icons, Blacklist `#15`–`#1` progress tracking, Gamerscore, unlock timestamps, and local offline persistence. |
| **PC Quality-of-Life** | Toggleable **`F2`** context-aware PC controls overlay (auto-switches between menus and driving), **`F3`** FPS/frame-time HUD (also toggleable in the launcher), and automatic pause + audio mute on `Alt+Tab`. |
| **Safe & Atomic Saves** | Import, export, and restore save profiles with FNV-1a integrity manifests, automatic previous-save backups, and Safe Mode recovery after display/mod startup failures. |

---

## Getting Started

### Windows installer

1. Download the Windows x64 setup package from [Releases](https://github.com/ReLifted/MostWanted-recomp/releases/latest). Setup registers the game with [ReLifted Launcher](https://github.com/ReLifted/Launcher) and reuses an existing installation. If .NET 10 Desktop Runtime x64 is missing, setup downloads it from Microsoft and requests permission to install it.
2. Open **Most Wanted ReLifted.exe** or its shortcut. The shared library selects Most Wanted, including when another game already opened the launcher.
3. Choose **Set up**. In the original game launcher, select your compatible Xbox 360 ISO or a folder containing `default.xex`. Start the game to prepare the shader library. Later launches can use **Play** directly.

### Portable Windows build

Extract the complete ZIP and keep `Most Wanted ReLifted.exe`, `relifted.game.json` and `data\` together. Open the game executable. It uses the shared launcher when installed and the portable copy otherwise. The portable launcher requires .NET 10 Desktop Runtime x64.

### Build from source

1. Clone this repository and run `powershell -NoProfile -ExecutionPolicy Bypass -File tools/relifted/setup_and_build.ps1` (auto-installs build tools via `winget`), or follow the [Windows build guide](docs/windows-build.md) for a manual/offline build.
2. Run `tools/relifted/build_eu.ps1` in PowerShell (PAL Europe is the default build).
3. Launch **Most Wanted ReLifted.exe** in your private `build/run-pc-eu/` directory (keep the starter next to its `data/` folder).
4. In **Diagnostics**, click **Verify copy** to check the executable fingerprint, required archives, video files, and available storage.

For packaging, set `RELIFTED_LAUNCHER_DIR` to a directory containing `ReLiftedLauncher.exe` and `ReLifted-Launcher-0.1.2-win-x64-Setup.exe` from the [v0.1.2 release](https://github.com/ReLifted/Launcher/releases/tag/v0.1.2). The build scripts also recognize a sibling launcher checkout with published artifacts. The installer build checks both SHA-256 hashes and produces the setup package and portable ZIP. A source build can still use the original game launcher if the portable executable is unavailable.

The original game launcher defaults to English and supports **Spanish, Portuguese, German, Italian, French**, and the Windows system language under **Settings**.

---

## Launcher, Controls & Overlays

The shared library exposes resolution, aspect ratio, frame limit, FOV, graphics and save slots. The default profile uses the game's regular save location. Separate slots pass their own `--user_data_root` to the game. Uninstalling unregisters Most Wanted and keeps saves and the shared library.

Use **Open original launcher** for copy selection, shader preparation, wheel mapping, achievements and diagnostics. You can also run `"Most Wanted ReLifted.exe" --nfsmw_lanzador=true` directly.

The original launcher features a horizontal navigation bar, built-in vector art (replaceable with an optional `data/portada.png`), and full keyboard/gamepad navigation (mouse, controller bumpers `LB`/`RB`, or `Ctrl + Page Up / Page Down`).

### Default Keyboard & In-Game Shortcuts

| Key | Context | Action |
| --- | --- | --- |
| `WASD` / `Arrow keys` | Driving & Menus | Steer / accelerate / brake or navigate menus |
| `Enter` / `Esc` / `Backspace` | Menus | Accept (`A`) / Back (`B`) / Secondary action (`X`, e.g. Challenge Rival) |
| `Space` / `Shift` / `Ctrl` | Driving | Handbrake (`A`) / Nitrous (`B`) / Speedbreaker (`X`) |
| `F1` | In-game | Return to the launcher during a normal game session |
| `F2` | In-game | Toggle the context-aware **PC Controls** overlay (menus vs. driving) |
| `F3` | In-game | Toggle the **FPS & Performance** HUD (also configurable in Launcher → Graphics) |
| `F4` | In-game | Open live graphics adjustments (MSAA, sky glow, color grading, post-processing) |
| `F7` | In-game | Open the **Xbox 360 Achievements** overlay |
| `Alt + Tab` | In-game | Automatically pauses the race (`Esc`) and mutes game audio while unfocused |

### Launcher Tabs Overview

- **Graphics:** GPU & monitor selection, display mode (Fullscreen / Borderless / Windowed), internal resolution, FPS cap (**Unlimited** by default), **Show FPS** toggle, MSAA, aspect ratio, FOV, and 8 custom color controls.
- **Controls:** Dual keyboard bindings per action, stick/trigger deadzones & sensitivity, full gamepad remapping, steering wheels, and pedals.
- **Audio:** Playback device selection, master volume, and mute toggle (falls back to Windows default device if a saved device is unavailable).
- **Save Data:** Import, export, and restore save profiles backed by FNV-1a manifests and atomic replacement.
- **Achievements:** View all 15 Xbox 360 Blacklist achievements (`#15` to `#1`), Gamerscore progress bar, official icons, unlock timestamps, and filters (*All / Unlocked / Locked*).
- **Cheats & Settings:** Local cheats (`data/nfsmw_trucos.txt`), optional `data/mods/` overrides, shader regeneration, Safe Mode recovery, and quick links to logs/saves.

---

## Editions and Experimental Features

| Disc | Build Option | Module | Test Status |
| --- | --- | --- | --- |
| **PAL Europe** | `-Edition eu` | `nfsmw_eu.dll` | Tested locally |
| **PAL Spain, France, Germany, Italy** | `-Edition es`, `fr`, `de`, or `it` | `nfsmw_es.dll` | Shared PAL layout, pending disc tests |
| **USA** | `-Edition usa -AddressTable <table.tsv>` | `nfsmw_usa.dll` | Requires verified private address map, pending disc tests |

Use `-Source <path>` to override the configured ISO or folder. Each edition uses a separate build directory. The USA path reads the ES-to-USA table from [tools/editions/](tools/editions/) and stops on unverified addresses.

- **4K Rendering:** Uses a 1920 × 1080 guest allocation and renders at 2× width and height in Vulkan. High MSAA settings significantly increase VRAM usage.
- **Ultrawide (21:9 / 32:9):** Aspect ratio is independent of internal resolution. Menus remain 16:9 while driving expands the camera to fill ultrawide monitors with centered HUD instruments.
- **High Refresh & FOV:** 21:9, 32:9, custom FOV, and uncapped/high-refresh modes (120 / 144 / Unlimited FPS) are active by default or selectable in Graphics; switch back to 16:9, 100% FOV, and 60 FPS for the classic baseline experience.
- **Local Mods:** Opt-in via **Settings**; mirror original disc paths inside `data/mods/` to replace BIN, WMV, MUS, or ABK assets without touching your ISO or saves.
- **Cheats & AI Assist:** `data/nfsmw_trucos.txt` supports custom memory cheats; PAL Europe also includes two optional AI driver presets (disabled by default).

---

## Verification

Run the public synthetic test suite without an ISO or network connection:

```powershell
python -B -X utf8 tools/relifted/test_m7_public.py
```

Additional documentation:
- [Gameplay Coverage Matrix](docs/m5-coverage-matrix.md)
- [Performance & Compatibility Matrix](docs/m6-performance-matrix.md)
- [Launcher & Renderer Verification](docs/relifted-verification.md)
- [Release Checklist](docs/m7-release-checklist.md)

## License and Credits

Most Wanted ReLifted is distributed under the [GNU General Public License v3.0](LICENSE). See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for third-party notices and library licenses.

*Need for Speed and Most Wanted are trademarks of Electronic Arts. Xbox 360 is a trademark of Microsoft. This project is independent and has no affiliation with either company.*
