# Most Wanted ReLifted — Native x64 Plugin & `.asi` SDK

Most Wanted ReLifted supports opt-in native Windows **x64** binary plugins (`.asi` and `.dll`) in:

- `data/scripts/*.asi`
- `data/plugins/*.asi`
- `data/plugins/*.dll`

Enable plugin loading with `nfsmw_plugins = true` in `data/nfsmw.toml` (or `--nfsmw_plugins=true`). Plugins are disabled by default and automatically disabled during Safe Mode recovery.

> **Note on legacy PC `speed.exe` `.asi` mods:** Classic 32-bit x86 `.asi` files compiled for the 2005 Windows `speed.exe` patch x86 virtual addresses and Direct3D 9 vtables. Because Most Wanted ReLifted is a 64-bit static recompilation of the Xbox 360 PowerPC executable, 32-bit x86 `.asi` binaries are detected at startup and skipped cleanly with a log warning rather than crashing.

## Minimal Example Plugin (`hello_relifted.asi`)

Copy [relifted_plugin_api.h](../app/src/plugins/relifted_plugin_api.h) and compile with Clang or MSVC (`x64`):

```cpp
#include "relifted_plugin_api.h"
#include <cstdio>

static const ReliftedPluginAPI* g_api = nullptr;

extern "C" __declspec(dllexport) bool ReliftedPluginInit(const ReliftedPluginAPI* api) {
  if (!api || api->abi_version != RELIFTED_PLUGIN_API_VERSION) return false;
  g_api = api;
  char msg[128];
  std::snprintf(msg, sizeof(msg), "Loaded on edition=%s (family=%s)", api->edition, api->edition_family);
  api->LogInfo("hello", msg);
  return true;
}

extern "C" __declspec(dllexport) void ReliftedPluginOnFrame(uint64_t frame_index) {
  if (g_api && frame_index == 60) {
    g_api->LogInfo("hello", "Reached 60 rendered frames!");
  }
}

extern "C" __declspec(dllexport) void ReliftedPluginShutdown(void) {
  if (g_api) g_api->LogInfo("hello", "Shutting down cleanly.");
}
```

Compile with Clang (x64):

```powershell
clang++ -shared -O2 hello_relifted.cpp -o data/scripts/hello_relifted.asi
```

## Available API Capabilities (`ReliftedPluginAPI` v1)

- **Big-endian guest Xbox 360 memory R/W**: `ReadU8/U16/U32/F32`, `WriteU8/U16/U32/F32`, `ReadBytes`, `WriteBytes`, `IsGuestMemoryWritable`, `GuestMemBase`
- **Edition awareness**: `edition`, `edition_family`, `host_version`
- **CVar configuration**: `GetCvar`, `SetCvar`
- **Logging**: `LogInfo`, `LogWarn`, `LogError`
- **Guest PPC function hooking**: `GetGuestFunction`, `SetGuestFunction`
- **Per-frame callbacks**: `ReliftedPluginOnFrame` export or `RegisterFrameCallback`
