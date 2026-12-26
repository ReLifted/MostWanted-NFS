// nfsmw - opt-in native x64 binary plugin / .asi loader (data/scripts/*.asi, data/plugins/*.dll).
#pragma once

#include "relifted_plugin_api.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>

namespace rex {
class Runtime;
}

namespace nfsmw::plugins {

enum class PeArch {
  kInvalid = 0,
  kX86_32 = 1,
  kX64_64 = 2,
  kOther = 3,
};

// Inspects a Windows PE header on disk to distinguish x64 ReLifted plugins from 32-bit PC speed.exe .asi files.
PeArch InspectPeArchitecture(const std::filesystem::path& path);

// Loads all enabled plugins from <exe_dir>/scripts/*.asi and <exe_dir>/plugins/*.{asi,dll}
// when nfsmw_plugins is true. Returns the number of loaded plugins.
size_t LoadAll(rex::Runtime* runtime);

// Invokes all registered per-frame plugin callbacks (safe to call from render/swap path).
void TickFrame(uint64_t frame_index);

// Shuts down and unloads all loaded plugins cleanly in reverse order.
void ShutdownAll();

// Number of currently loaded plugins.
size_t LoadedCount();

}  // namespace nfsmw::plugins
