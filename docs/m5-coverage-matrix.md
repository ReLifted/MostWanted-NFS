# M5 · Local Coverage Matrix (Most Wanted ReLifted)

Public record of local coverage tests for **Windows x64 + Vulkan (PAL Europe edition)**. All tests run completely offline on disposable local save copies, with zero telemetry or network traffic.

## Reference environment
- **OS:** Windows 10/11 x64
- **Graphics backend:** Native Vulkan 1.1 (dedicated NVIDIA RTX 4060 Ti)
- **Tested edition:** Xbox 360 PAL Europe (`eu`)
- **Reproducible script:** [test_m5_coverage.ps1](../tools/relifted/test_m5_coverage.ps1)

## Results by functional area

| M5 Area | Verified scope | Status | Evidence / Notes |
|---|---|---|---|
| **Career (prologue, free roam, and saving)** | Full prologue, profile creation and load, free roam entry (`state=6`), atomic save backups with FNV-1a manifest (`actual`/`anterior`), and corruption-free reload | Verified (opening segment + persistence) | Verified via `M5.1` (`test_m5_coverage.ps1`) and interactive play. Full continuous campaign through Blacklist #1 and credits pending manual playthrough. |
| **In-game overlays (SMS, Pause, Map, Blacklist)** | Automatic detection of modal `FEPackage` screens (`priority < 100`) over `state=6`: keyboard switches to menu mode (`Esc` = `B` Back/Done, `Enter` = `A`, `Backspace` = `X`) and immediately returns to driving on close | Verified | Verified live on `InGameBackground.fng` (Pause), `WorldMapMain.fng` (Map), and Cingular SMS; zero flicker and clean exit with `Esc`. |
| **Quick Race and Y button (#42)** | Quick Race navigation, 1080p @ 60 FPS load, AI-assisted driving, `Y` button input (`C` on keyboard), and Pause/Resume | Verified (automated) | `M5.2` passed (`vk=True`, `y_input=True`, 0 fatal errors). Full Challenge Series pending manual playthrough. |
| **Audio and video (WMV3 + XMA + SDL3)** | FFmpeg WMV3 decoding (`0` rejected frames, `Y max = 0` deviation), XMA audio server (`0x00000000`), glitch-free SDL3 stream (`0` starvation silence frames) | Verified | Verified in `M5.1` and `M5.2` across logos, intro cutscenes, menus, and city driving. |
| **Controls and accessibility (keyboard + gamepad)** | Clean menu/driving separation with no conflicting legacy keys, `XInputGetKeystroke` support for Xbox 360 dialogs, keyboard + gamepad coexistence, and launcher navigation | Verified (keyboard + virtual pad) | Dual physical gamepads for split-screen and physical steering wheel/pedals pending hardware testing. |
| **Offline isolation** | Per-process audit of TCP connections and UDP endpoints during startup and gameplay | Verified | `M5.3` passed: `0` TCP connections and `0` UDP sockets opened by the game. |
| **Pursuits and Garage/Customization** | Renderer and vehicle/city rendering in free roam | Partial (extended manual test pending) | High heat levels, impound, shops, and deep customization pending a continuous campaign run. |
| **Split-screen (2 players)** | Multi-controller enumeration in `InputSystem` | Pending physical hardware test | Requires 2 physical controllers connected simultaneously to test P2 join, rematch, and disconnect/reconnect. |

## Repeating the automated verification

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/relifted/test_m5_coverage.ps1
```

Detailed reports and full logs are written exclusively outside the repository (in the private local logs folder).
