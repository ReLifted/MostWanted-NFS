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

[![Windows x64](https://img.shields.io/badge/Platform-Windows%2010%2F11%20x64-0078D6?style=for-the-badge&logo=windows)](https://github.com/ReLifted/MostWanted-NFS/releases/latest)
[![Vulkan 1.1](https://img.shields.io/badge/Renderer-Native%20Vulkan%201.1-AC162C?style=for-the-badge&logo=vulkan)](#performance--benchmarks)
[![Offline](https://img.shields.io/badge/Mode-100%25%20Offline-2EA043?style=for-the-badge)](#)
[![License: GPL-3.0](https://img.shields.io/badge/License-GPL--3.0-FFA453?style=for-the-badge)](LICENSE)

[Screenshots](#screenshots) · [Performance](#performance--benchmarks) · [Getting Started](#getting-started) · [Launcher & Controls](#launcher-controls--overlays) · [Editions](#editions-and-experimental-features) · [Building](docs/windows-build.md) · [Contributing](CONTRIBUTING.md)

</div>

---

**Most Wanted ReLifted** translates the original Xbox 360 PowerPC executable from your own copy of *Need for Speed: Most Wanted (2005)* into native x64 C++ ahead of time—**not an emulator**. It runs natively on Windows 10 and 11 with a custom Vulkan 1.1 renderer, SDL3 input/audio, FFmpeg WMV3 video decoding, and an integrated multi-language launcher.

> [!IMPORTANT]
> **Offline gameplay:** Once setup is complete, the game runs locally without an account. Online catalog downloads are optional. This repository contains source code only—supply your own compatible Xbox 360 disc image (`.iso`) or extracted folder containing `default.xex`. **Supported editions:** **PAL Europe (`eu`)**, **USA (`usa` / NTSC-U)**, and **Japan (`jpn` / NTSC-J)** (verified out of the box), as well as **PAL Spain (`es`)**, **France (`fr`)**, **Germany (`de`)**, and **Italy (`it`)**.

---

## Screenshots

Captured in-game at **1920 × 1080** with native Vulkan 1.1 and uncapped FPS (`F3` performance HUD visible in the top-left corner):

| Free Roam — Overcast (335.3 FPS · 2.98 ms) | Heat x4 Police Pursuit (353.3 FPS · 2.83 ms) |
| :---: | :---: |
| ![Free Roam Driving](docs/screenshots/free-roam.jpg) | ![Heat 4 Pursuit](docs/screenshots/pursuit-highway.jpg) |

| Safe House Menu (547.1 FPS · 1.83 ms) |
| :---: |
| <img src="docs/screenshots/safehouse-menu.jpg" alt="Safe House Menu at 547.1 FPS" width="640"> |

### Dynamic On-Screen Button Prompts

On-screen controller prompts automatically hot-swap at runtime to match the last-used input device (**Keyboard & Mouse**, **PlayStation DualShock/DualSense**, or **Xbox 360**), reflecting live `keybind_*` remaps and menu-vs-driving context (`nfsmw_iconos_botones` in `F4` → **Input**):

| Keyboard & Mouse (`ESC` / `ENTER`) | PlayStation (`○` / `×`) | Xbox 360 (`B` / `A`) |
| :---: | :---: | :---: |
| ![Keyboard and Mouse Prompts](docs/screenshots/prompts-keyboard.jpg) | ![PlayStation Prompts](docs/screenshots/prompts-playstation.jpg) | ![Xbox 360 Prompts](docs/screenshots/prompts-xbox.jpg) |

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

---

## Key Features

| Feature | Details |
| --- | --- |
| **Native Performance** | Ahead-of-time PowerPC-to-C++ recompilation with native Vulkan 1.1 rendering; **Unlimited FPS** enabled by default (250–420 FPS in gameplay, 480–700 FPS in menus on mid-range hardware). |
| **Modern Display Support** | Auto native resolution, 1080p/1440p/4K rendering, MSAA, **AMD FSR1 (EASU + RCAS) & CAS spatial upscaling**, **native HDR10 (BT.2020 PQ)** on Vulkan & D3D12, **Direct3D 12 alternative backend + auto-fallback**, fullscreen/borderless/windowed live switching, custom FOV, 21:9 & 32:9 ultrawide driving, and 8 real-time color grading sliders. |
| **Shared ReLifted Launcher** | Open Most Wanted from the same library as other ReLifted games, configure display settings, select a save slot and manage artwork. |
| **Original game launcher (6 languages)** | Configure graphics, keyboard/gamepad/wheel mappings, audio devices, save profiles, cheats, and diagnostics before launching—in English, Spanish, Portuguese, German, Italian, or French. |
| **Xbox 360 Achievements** | Dedicated **Achievements** tab in the launcher and in-game **`F7`** overlay with official icons, Blacklist `#15`–`#1` progress tracking, Gamerscore, unlock timestamps, and local offline persistence. |
| **PC Quality-of-Life** | **Dynamic on-screen button prompts** (`nfsmw_iconos_botones`, auto hot-swap between high-res **Keyboard & Mouse** keycaps reflecting live `keybind_*` remaps + menu/driving context, **PlayStation** DualShock/DualSense icons, and native **Xbox 360** icons), toggleable **`F2`** context-aware PC controls overlay, **`F3`** FPS/frame-time HUD, and automatic pause + audio mute on `Alt+Tab`. |
| **Safe & Atomic Saves** | Import, export, and restore save profiles with FNV-1a integrity manifests, automatic previous-save backups, and Safe Mode recovery after display/mod startup failures. |

---

## Getting Started

### Windows x64 downloads

- [Download the v0.2.1 installer](https://github.com/ReLifted/MostWanted-NFS/releases/download/v0.2.1/MostWanted-ReLifted-0.2.1-Setup.exe) to install Most Wanted and register it with the shared ReLifted Launcher.
- [Download the v0.2.1 portable ZIP](https://github.com/ReLifted/MostWanted-NFS/releases/download/v0.2.1/MostWanted-ReLifted-0.2.1-Windows-x64.zip), extract the full archive and open **Most Wanted ReLifted.exe**. The portable launcher requires .NET 10 Desktop Runtime x64.

In either package, configure your compatible Xbox 360 copy under **Game Settings**. PAL Europe (`eu`), USA (`usa`), and Japan (`jpn`) are verified editions. SHA-256 checksums are available on the [v0.2.1 release page](https://github.com/ReLifted/MostWanted-NFS/releases/tag/v0.2.1).

### Build from source on Windows

1. Download `MostWanted-ReLifted-Source-*.zip` from [Releases](https://github.com/ReLifted/MostWanted-NFS/releases/latest) and extract it, or clone this repository. The v0.2.1 release includes the source, build tools and a SHA-256 checksum.
2. From the project folder, run `powershell -NoProfile -ExecutionPolicy Bypass -File tools/relifted/setup_and_build.ps1`. The setup assistant can install missing build tools through `winget`. For manual or offline setup, follow the [Windows build guide](docs/windows-build.md).
3. Select your compatible Xbox 360 ISO or extracted folder containing `default.xex`. PAL Europe (`eu`), USA (`usa`), and Japan (`jpn`) are verified out of the box. The assistant builds the game in a private workspace and offers to launch it.
4. For later sessions, open **Most Wanted ReLifted.exe** in the private `build/run-pc-eu/` directory (keep the executable next to its `data/` folder).

### Using the shared ReLifted Launcher

The Windows setup package registers Most Wanted with [ReLifted Launcher](https://github.com/ReLifted/Launcher) and reuses an existing installation. The portable package uses the installed launcher when available or its bundled copy otherwise. Keep `Most Wanted ReLifted.exe`, `relifted.game.json` and `data/` together. The shared and portable launchers require .NET 10 Desktop Runtime x64.

Open **Most Wanted ReLifted.exe** to manage the game in the shared library. Set your Xbox 360 copy path (`ISO` or extracted folder containing `default.xex`) under **Game Settings**, configure graphics or **Controls & Profiles**, and click **Play**. Shaders are generated automatically on the first launch.

## Windows packages

After building the game, use Inno Setup 6 (6.3 or later) and the launcher artifacts pinned in `tools/launcher-release.json`. Set `RELIFTED_LAUNCHER_DIR` to that release directory or use a sibling ReLifted Launcher checkout.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/build_release.ps1 -Version 0.2.1
```

`build/release/` contains `MostWanted-ReLifted-0.2.1-Setup.exe`, `MostWanted-ReLifted-0.2.1-Windows-x64.zip` and their SHA-256 files. Pass `-PortableOnly` to skip the installer and the Inno Setup dependency.

Install for the current Windows user or extract the entire ZIP into a separate directory. Open **Most Wanted ReLifted.exe**. Keep it beside `relifted.game.json` and `data/`. Setup registers the manifest and creates a shortcut to the shared launcher. Uninstalling preserves player data. The ZIP includes a fallback under `data/` for computers without a shared installation and requires .NET 10 Desktop Runtime x64.

Use `-Edition eu` (default), `es`, `fr`, `it`, `de`, `usa`, or `jpn` with the corresponding runtime. Supply `-RuntimeDir` for a build outside the usual runtime folder. Keep each edition in a separate output directory. The native starter build uses the same LLVM and Visual Studio tools as before.

---

## Launcher, Controls & Overlays

The shared **ReLifted Launcher** manages display/graphics settings, game copy selection (`nfsmw_juego`), separate save slots (`--user_data_root`), and full **Controls & Profiles** (keyboard & mouse with dual slots + mouse buttons, gamepad remapping & deadzones, steering wheel axes/buttons, and overlay hotkeys). Uninstalling unregisters Most Wanted and keeps saves and the shared library.

### Default Keyboard & In-Game Shortcuts

| Key | Context | Action |
| --- | --- | --- |
| `WASD` / `Arrow keys` | Driving & Menus | Steer / accelerate / brake or navigate menus |
| `Enter` / `Esc` / `Backspace` | Menus | Accept (`A`) / Back (`B`) / Secondary action (`X`, e.g. Challenge Rival) |
| `Space` / `Shift` / `Ctrl` | Driving | Handbrake (`A`) / Nitrous (`B`) / Speedbreaker (`X`) |
| `F2` | In-game | Toggle the context-aware **PC Controls** overlay (menus vs. driving) |
| `F3` | In-game | Toggle the **FPS & Performance** HUD (also configurable in ReLifted Launcher) |
| `F4` | In-game | Open live graphics adjustments (display, aspect ratio, FOV, color grading, post-processing) |
| `F7` | In-game | Open the **Xbox 360 Achievements** overlay |
| `Alt + Tab` | In-game | Automatically pauses the race (`Esc`) and mutes game audio while unfocused |

---

## Editions and Experimental Features

| Disc | Build Option | Module | Test Status |
| --- | --- | --- | --- |
| **PAL Europe** | `-Edition eu` | `nfsmw_eu.dll` | Tested locally |
| **USA (NTSC-U)** | `-Edition usa` | `nfsmw_usa.dll` | Tested locally (built-in address map) |
| **Japan (NTSC-J)** | `-Edition jpn` | `nfsmw_jpn.dll` | Tested locally (built-in address map) |
| **PAL Spain, France, Germany, Italy** | `-Edition es`, `fr`, `de`, or `it` | `nfsmw_es.dll` | Shared PAL layout, pending disc tests |

Use `-Source <path>` to override the configured ISO or folder. Each edition uses a separate build directory. `eu`, `usa`, and `jpn` translate addresses automatically out of the box (an optional `-AddressTable <table.tsv>` override is still supported for `usa`/`jpn` and custom tables under [tools/editions/](tools/editions/)).

- **4K Rendering:** Uses a 1920 × 1080 guest allocation and renders at 2× width and height in Vulkan. High MSAA settings significantly increase VRAM usage.
- **Ultrawide (21:9 / 32:9):** Aspect ratio is independent of internal resolution. Menus remain 16:9 while driving expands the camera to fill ultrawide monitors with centered HUD instruments.
- **High Refresh & FOV:** 21:9, 32:9, custom FOV, and uncapped/high-refresh modes (120 / 144 / Unlimited FPS) are active by default or selectable in Graphics; switch back to 16:9, 100% FOV, and 60 FPS for the classic baseline experience.
- **Local Mods & Native x64 Plugins:** Opt-in via **Settings**; mirror original disc paths inside `data/mods/` to replace BIN, WMV, MUS, or ABK assets without touching your ISO or saves, or place native Windows x64 `.asi`/`.dll` plugins in `data/scripts/` / `data/plugins/` with `nfsmw_plugins = true` (see [docs/plugin-sdk.md](docs/plugin-sdk.md)).
- **Content Extras, Split-Screen & Opt-in LAN:** Live `F4` toggles for **Black Edition content** (bonus cars and challenges), **Quick Race police chases**, **2-player Split-Screen** (automatic Player 2 sign-in + `Keyboard P1 + Gamepad P2` or dual-gamepad routing), and opt-in **local LAN multiplayer** (`nfsmw_lan = true`, strictly restricted to private/loopback/broadcast LAN subnets; 100% offline by default).
- **Cheats & AI Assist:** `data/nfsmw_trucos.txt` supports custom memory cheats; PAL Europe also includes two optional AI driver presets (disabled by default).

---

## Verification

Run the public synthetic test suite without an ISO or network connection:

```powershell
python -B -X utf8 tools/relifted/test_m7_public.py
```

## Contributing

Contributions, bug reports, and edition testing are welcome! Please read [CONTRIBUTING.md](CONTRIBUTING.md) before opening an issue or pull request.

## License and Credits

Most Wanted ReLifted is distributed under the [GNU General Public License v3.0](LICENSE). See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for third-party notices and library licenses.

*Need for Speed and Most Wanted are trademarks of Electronic Arts. Xbox 360 is a trademark of Microsoft. This project is independent and has no affiliation with either company.*
