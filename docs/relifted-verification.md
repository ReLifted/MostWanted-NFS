# Launcher and renderer checks

## Local setup

These checks used a private PAL Europe copy, Windows 10, an RTX 4060 Ti and a 1920 × 1080 monitor. Each automated drive used a separate copy of the same benchmark profile and separate save and backup directories. The build, game data, traces and screenshots stay outside the repository.

## Display regression

1. Set **Graphics** to 3840 × 2160 internally and select 32:9. Use a standard 16:9 window.
2. Enter the main menu. The image should fill the window without vertical compression. A wider window should show the menu centered at 16:9.
3. Enter the city and resize the client area to 1280 × 360. Check that the view opens horizontally, the gauges remain circular and the HUD stays centered. Restore 16:9 and check for stale framing.
4. Check the Vulkan scene viewport in a renderer trace. A 4K scene should report 3840 × 2160 even when the presentation window is smaller. Intermediate effects and videos may use smaller surfaces.

The final run started at 960 × 540. The menu and city were checked visually at 1920 × 1017 and the city again at 1280 × 360. The trace showed a 3840 × 2160 viewport. Both gauges retained their shape. The menu and driving projections are selected at a frame boundary. Actual 4K and ultrawide monitors, cutscenes and split screen still need testing.

Run the standalone sizing and HUD checks with a C++20 compiler from the repository root.

```powershell
clang++ -std=c++20 tools/relifted/test_display.cpp -o "$env:TEMP/relifted-test-display.exe"
& "$env:TEMP/relifted-test-display.exe"
```

## Loading and frame pacing

The renderer now performs endian conversion in CPU memory before copying to mapped Vulkan staging memory. It submits a texture's mip levels together. The table shows individual city-entry frames from short runs. Upload time is part of the total frame time.

| Internal resolution | FPS cap | Uploads | Upload time | Total frame time |
| --- | ---: | ---: | ---: | ---: |
| 1920 × 1080 before changes | 144 | 1366 | 349.4 ms | 403.5 ms |
| 1920 × 1080 after changes | 144 | 1366 | 13.3 ms | 69.0 ms |
| 1920 × 1080 after changes | 120 | 1366 | 17.1 ms | 77.1 ms |
| 1920 × 1080 after changes | 60 | 1367 | 16.8 ms | 85.3 ms |
| 3840 × 2160 after changes | 60 | 1366 | 14.7 ms | 72.2 ms |

The 4K upload stage took 357.9 ms in an earlier run with the same upload count. Pipeline compilation and cache state also affect total frame time. A short hitch remains during city entry. The final 4K run reported 60 FPS in the city after loading.

Short drives reached 120 and 144 FPS. Vehicle traces showed similar movement at 20 seconds with the same AI driver sequence. Keep both caps experimental until timed races, countdowns, physics and replay timing have been compared over longer sessions. The short AI preset took control at 12 seconds and released it at 22 seconds.

## Launcher and compatibility

- Started the packaged application through **Most Wanted ReLifted.exe** with the host and DLLs in `data/`. Checked the English launcher, Play flow and F3 and F4 panels during development.
- **Verify copy** matched the executable SHA-256, found 11 required archives and 36 WMV files, and detected English video names. For an ISO it checks file extents and samples the ends of BIN files. Text language is inferred from the edition. This check cannot detect all corruption.
- Regenerated the PAL Europe code with no unresolved address mappings. Other editions still need their own disc tests. USA builds require a complete verified map.
- Tested mounting an empty mod directory. A full replacement pack, physical controllers, wheels, multiple GPUs and audio device failover still need hardware or content checks.

For the public, disc-free checks, run `python -B -X utf8 tools/relifted/test_m7_public.py`.
