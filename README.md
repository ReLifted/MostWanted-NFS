# Most Wanted ReLifted

Most Wanted ReLifted runs the Xbox 360 edition of **Need for Speed: Most Wanted (2005)** on Windows 10 and 11 x64. The build translates PowerPC code from your own copy into C++ ahead of time. The Windows application uses Vulkan for rendering, SDL3 for input and audio, and FFmpeg for cutscenes.

ReLifted runs offline. It has no accounts, telemetry, payment system or update service. This repository contains source code only. Supply your own compatible disc image or extracted game folder. Keep game data, generated source, shader libraries, binaries and saves outside Git.

## Getting started

### Windows 1-click installer or portable build (recommended — no build required)

1. Download **`MostWanted-ReLifted-0.1.0-Setup.exe`** (1-click installer) or **`MostWanted-ReLifted-0.1.0-Windows-x64.zip`** (portable folder) from [Releases](https://github.com/ReLifted/MostWanted-recomp/releases/latest).
2. Run the installer (installs into `%LOCALAPPDATA%\Most Wanted ReLifted` by default — no administrator rights or compiler required, and preserves existing saves/settings when updating), or extract the portable folder and open **`Most Wanted ReLifted.exe`**.
3. In the launcher, select your own Xbox 360 PAL Europe `.iso` (or extracted folder containing `default.xex`), and press **Play**. ReLifted reads your disc image directly and generates the local shader library on first use.

### Building from source (optional)

1. Clone this repository and double-click **`Build-ReLifted.bat`** (auto-installs tools via `winget`), or follow the [Windows build guide](docs/building.md) for a manual/offline build.
2. Run `tools/relifted/build_eu.ps1` in PowerShell (PAL Europe is the default build).
3. Open **Most Wanted ReLifted.exe** in your private `build/run-pc-eu/` directory. Keep the starter next to its `data/` folder.
4. In **Diagnostics**, select **Verify copy** to check the executable fingerprint, required data archives, video files and available storage.

The launcher defaults to English. **Settings** also offers Spanish, Portuguese, German, Italian, French and the Windows language. The game uses the language resources on your disc.

## Launcher and controls

The launcher has a horizontal menu and a built-in illustration. An optional `data/portada.png` replaces the artwork. Switch pages with the mouse, controller bumpers or Ctrl + Page Up / Page Down.

| Key | Action |
| --- | --- |
| WASD or arrow keys | Drive or navigate menus |
| Enter, Esc, Backspace | Select, go back, delete |
| Space, Shift, Ctrl | Handbrake, nitrous, Speedbreaker |
| F1 | Return to the launcher during a normal game session |
| F3 | Show FPS, frame time, CPU draw time, GPU time when available and resolution |
| F4 | Adjust antialiasing, sky glow, color treatment and post-processing while playing |

**Graphics** includes GPU and monitor selection, window size, borderless mode, quality presets and eight custom color controls. **Controls** supports two keyboard bindings per action, stick and trigger adjustment, gamepad remapping, wheels and pedals. **Audio** selects the playback device and master volume. The Windows default device is used if a saved device is unavailable.

**Save data** supports importing, exporting and restoring profiles. The runtime keeps current and previous backups with FNV-1a manifests and atomic replacement. Safe mode resets display and mod settings after a failed startup.

## Editions and experimental features

| Disc | Build option | Module | Test status |
| --- | --- | --- | --- |
| PAL Europe | `-Edition eu` | `nfsmw_eu.dll` | Tested locally |
| PAL Spain, France, Germany, Italy | `-Edition es`, `fr`, `de` or `it` | `nfsmw_es.dll` | Shared PAL layout, pending disc tests |
| USA | `-Edition usa -AddressTable <table.tsv>` | `nfsmw_usa.dll` | Requires a verified private address map, pending disc tests |

Use `-Source <path>` to override the configured ISO or folder. Each edition has a separate build directory. The USA path reads the ES-to-USA table from the [edition mapping tools](tools/editions/) and stops on unverified addresses. The bundled corrections alone are insufficient.

- **4K** uses a 1920 × 1080 guest allocation and renders the scene at twice the width and height in Vulkan. High MSAA settings can substantially increase VRAM use.
- **Aspect ratio** is independent of internal resolution. Menus stay at 16:9. During driving, 21:9 and 32:9 expand the camera up to the available window width and keep instruments in a centered 16:9 area. A 3840 × 2160 display stays at 16:9 even when an ultrawide option is selected.
- **21:9, 32:9, FOV, 120 FPS and 144 FPS** are experimental. Check the HUD, cutscenes and race timing for your setup. Use 16:9, 100% FOV and 60 FPS for the standard configuration.
- **Local mods** are opt-in. Enable them in Settings and mirror the original paths inside `data/mods/`. Existing BIN, WMV, MUS and ABK files can be replaced at load time. Use compatible game archives for texture packs. The ISO and saves remain separate.
- The **Cheats** page supports local definitions in `data/nfsmw_trucos.txt`. PAL Europe also has two optional AI driver presets. Both hand control to the game after 12 seconds. The short preset returns control 10 seconds later. They are disabled by default.

## Verification

Run the public tests without an ISO or network connection.

```powershell
python -B -X utf8 tools/relifted/test_m7_public.py
```

See the [development plan](PLAN.md), [gameplay coverage](docs/m5-coverage-matrix.md), [baseline performance results](docs/m6-performance-matrix.md), [launcher and renderer checks](docs/relifted-verification.md) and [release checklist](docs/m7-release-checklist.md).

## License and credits

ReLifted is distributed under the [GNU General Public License v3.0](LICENSE). See [upstream provenance](UPSTREAM_PROVENANCE.md) and [third-party notices](THIRD_PARTY_NOTICES.md) for inherited code and library credits.

Need for Speed and Most Wanted are trademarks of Electronic Arts. Xbox 360 is a trademark of Microsoft. This project is independent and has no affiliation with either company.
