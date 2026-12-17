# Building on Windows x64 (Vulkan)

The build runs in two stages, always inside a private directory **outside Git**:

1. Verify your original copy in read-only mode and generate the C++ code from your `default.xex`.
2. Build the host (`nfsmw.exe`), edition module (`nfsmw_eu.dll`), and starter (`Most Wanted ReLifted.exe`) with Clang 20 and Vulkan.

Generated code and compiled binaries contain code derived from your disc and **must never be committed to Git or redistributed**.

## Quick PowerShell setup (recommended)

If you downloaded a source release ZIP (or cloned the repository), run the setup assistant in PowerShell from the root folder:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/relifted/setup_and_build.ps1
```

The assistant (`tools/relifted/setup_and_build.ps1`) will:
1. Check for **Git**, **Python 3.10+**, **LLVM/Clang 20+**, **Visual Studio C++ Build Tools**, **CMake**, and **Ninja** — and offer/install missing ones automatically via `winget`.
2. Open a Windows file picker for your Xbox 360 `.iso` (or extracted folder with `default.xex`) and verify it in read-only mode.
3. Cache the open-source ReXGlue SDK v0.10.0 third-party libraries in `%LOCALAPPDATA%\ReLifted\MostWanted-local` (outside the repository).
4. Build `Most Wanted ReLifted.exe` and `data\` (`nfsmw.exe`, `nfsmw_<edition>.dll`, `rexruntime.dll`, `rexgpu-xenos.dll`) and offer to launch the game immediately.

Optional command-line flags for `tools/relifted/setup_and_build.ps1`:
- `-Source "<path to .iso or folder>"` — skip the file picker
- `-Workspace "<private folder>"` — store the build outside `%LOCALAPPDATA%`
- `-NoAutoInstall` — fail instead of invoking `winget` when a tool is missing
- `-CheckToolsOnly` — verify the toolchain without building

## Requirements (manual setup)

- Windows 10/11 x64 and a Vulkan 1.1+ compatible GPU
- LLVM/Clang 20 (`clang`, `clang++`, `lld-link`)
- Visual Studio Build Tools with C++ and Windows 10 SDK
- CMake 3.25+, Ninja, and Python 3.10+
- Your own compatible copy of the game (`.iso` or extracted folder with `default.xex`, `NFS/`, and `Movies/`)

## Recommended flow (PAL Europe)

### 1. Enable local anti-leak Git hooks

```powershell
git config core.hooksPath .githooks
python -B -X utf8 tools/relifted/test_repo_hygiene.py
```

### 2. Verify your copy in read-only mode

```powershell
python -B -X utf8 tools/relifted/verify_game_copy.py "<path to your .iso or folder>" --workspace "<private local folder>"
```

### 3. Configure private paths outside Git

Create a private `config.local.json` file outside the repository (for example `D:\ReLifted\MostWanted-local\config.local.json`) pointing to your repository, private workspace, ISO copy, and toolchain:

```json
{
  "schema_version": 1,
  "project_root": "D:\\ReLifted\\MostWanted-recomp",
  "local_root": "D:\\ReLifted\\MostWanted-local",
  "iso_path": "<path to your Xbox 360 PAL Europe ISO>",
  "edition": "eu",
  "tools": {
    "llvm_dir": "D:\\ReLifted\\MostWanted-local\\tools\\llvm-20.1.8",
    "vs_buildtools": "C:\\Program Files (x86)\\Microsoft Visual Studio\\18\\BuildTools",
    "thirdparty_cache": "D:\\ReLifted\\MostWanted-local\\cache\\rexglue-sdk-v0.10.0"
  }
}
```

### 4. Build the full project

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/relifted/build_eu.ps1 -ConfigPath "D:\ReLifted\MostWanted-local\config.local.json" -CleanWorktree -CleanBuild -Jobs 8
```

The script performs these steps:
1. Assembles a private copy of the SDK with the offline third-party cache (`tools/relifted/prepare_sdk.py`).
2. Builds the `rexglue.exe` code generator privately if it does not already exist.
3. Extracts `default.xex` into private temporary space, generates `rexglue.cmake`, translates and verifies PAL Europe addresses, and runs `rexglue codegen`, `tools/rewrite_direct_calls.py`, and `tools/literal_guards.py` (`tools/relifted/prepare_eu_tree.py`).
4. Builds `nfsmw.exe`, `nfsmw_eu.dll`, and `Most Wanted ReLifted.exe` with Clang 20 and Vulkan, and stages the runnable layout under `build/run-pc-eu/` (`Most Wanted ReLifted.exe` next to `data/`).

On first launch, the application automatically generates the local shader library `nfsmw_shaders_eu.nfsp` from your ISO.
