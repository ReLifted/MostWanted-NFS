# M6 · Performance and Compatibility Matrix (Most Wanted ReLifted)

Repeatable measurements (3 consecutive runs per configuration) on **Windows 10 x64 + native Vulkan 1.1**, using the **Xbox 360 PAL Europe (`eu`)** edition with a pre-generated shader cache in city free roam (Rockport, ~2,350 draw calls per frame, shadows, reflections, and cubemap active).

## Reference hardware measured
- **OS:** Windows 10 x64 (`10.0.19045`)
- **CPU:** AMD Ryzen 7 5800X (8 cores)
- **GPU:** NVIDIA GeForce RTX 4060 Ti (native Vulkan 1.1)
- **Reproducible script:** [bench_m6_performance.ps1](../tools/relifted/bench_m6_performance.ps1)

## Uncapped FPS results (Unlimited frame limit, default PC preset, 1920×1080)

Measured on the same reference hardware (AMD Ryzen 7 5800X + NVIDIA GeForce RTX 4060 Ti, native Vulkan 1.1, warm shader cache):

| Scenario | Min FPS | Average FPS | Peak FPS | Avg. frame time | Speedup vs. Xbox 360 (30 FPS) |
|---|---:|---:|---:|---:|---:|
| **Menus / Safe House** | 480 FPS | **580 FPS** | 700 FPS | ~1.7 ms | **19.3x** |
| **Low-density areas (free roam)** | 300 FPS | **340 FPS** | 420 FPS | ~2.9 ms | **11.3x** |
| **High-speed driving** | 250 FPS | **330 FPS** | 380 FPS | ~3.0 ms | **11.0x** |
| **Free-roam driving (rain)** | — | **~300 FPS** | — | ~3.3 ms | **10.0x** |
| **High-density areas** | 260 FPS | **290 FPS** | 350 FPS | ~3.4 ms | **9.7x** |
| **Active race (with AI opponents)** | — | **~250 FPS** | — | ~4.0 ms | **8.3x** |

## Baseline results (3 runs per mode, warm shader cache)

| Configuration | Valid runs | Median FPS | Median frame time | Frame time (P95 / P99)* | Worst steady city frame | Median / P95 GPU | CPU draw + Present | Max peak RAM | Shaders translated in city | Fatal errors |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **1280×720 @ 30 FPS** *(baseline)* | 3 / 3 | **30.0** | 33.33 ms | 35.71 / 35.71 ms | 34.7 ms (`0` > 40 ms) | 5.02 / 5.06 ms | 2.23 + 0.21 ms | 1,560 MB | 0 | 0 |
| **1920×1080 @ 60 FPS** *(target)* | 3 / 3 | **60.0** | 16.67 ms | 18.12 / 18.12 ms | ~18.2 ms (`0` > 40 ms) | 4.70 / 4.98 ms | 2.29 + 0.19 ms | 1,564 MB | 0 | 0 |
| **2560×1440 @ 60 FPS** *(high res)* | 3 / 3 | **60.0** | 16.67 ms | 17.99 / 17.99 ms | **18.2 ms** (`0` > 40 ms) | 4.84 / 5.52 ms | 2.31 + 0.19 ms | 1,594 MB | 0 | 0 |

*\*Notes on P95/P99 and > 100 ms pauses:*
- **Startup to menu:** `2.02–2.26 s`.
- **Initial city-entry pause analyzed (M6 requirement):** In the original M6 baseline, every run showed exactly **1 slow frame (`352–397 ms`)** on the first city frame (`state=6`) due to synchronous uploading of **244 city textures (~33.2 MB, 1,104 uploads = ~318 ms)**. Subsequent batched staging optimizations reduced texture upload time from **~349–358 ms to ~13–17 ms** (full city-entry frame **69–85 ms**); see [relifted-verification.md](relifted-verification.md). Once in steady driving, the worst measured frame stays at **18.1–18.2 ms at 60 FPS** with **`0` frames > 40 ms**, **`0` pipelines created**, and **`0` shaders translated**.
- **M6 target (1080p @ 60 FPS):** met in steady state (locked 60.0 FPS, 16.67 ms median, ≤ 18.2 ms worst steady frame, GPU ~4.7 ms with ample headroom).
- **Audio:** `0` dropouts in 8 of 9 runs (`65` isolated frames during initial load in 1080p@60 run 3, zero dropouts during steady driving).

## Compatibility and mode matrix

| Category | Configuration | Status |
|---|---|---|
| **GPU / Drivers** | NVIDIA RTX 4060 Ti (Windows 10 x64, Vulkan 1.1) | **Measured and stable** (720p@30, 1080p@60, 1440p@60, Vulkan 4K@60) |
| **GPU / Drivers** | AMD Radeon (Windows 10/11) | Not tested physically *(hardware pending)* |
| **GPU / Drivers** | Intel Arc / iGPU and hybrid laptops | Not tested physically *(GPU enumeration and safe-mode fallback implemented)* |
| **Window / Fullscreen** | Fullscreen, Borderless, Windowed, minimize/restore, focus switch, `Alt+Enter`, `Alt+F4` | **Verified** (live display switching without Vulkan device loss, stuck cursor, or close deadlock) |
| **Safe-mode recovery** | Crash during display change or invalid adapter selection | **Verified** (`nfsmw_arranque_pendiente.flag` resets display/mods safely) |
| **Advanced resolutions / refresh rates** | 4K (3840×2160), 120/144 FPS, and ultrawide (21:9 / 32:9) | **Available** — Vulkan 4K verified visually on 1080p display; 120/144 FPS and ultrawide remain **experimental** pending long-session and physical monitor tests |

## Repeating the benchmark

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/relifted/bench_m6_performance.ps1
```

Raw logs and local JSON outputs are written exclusively to the private folder outside Git.
