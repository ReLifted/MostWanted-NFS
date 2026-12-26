// nfsmw - native x64 binary plugin / .asi loader implementation.

#include "plugin_loader.h"

#include "../edicion.h"

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/function_dispatcher.h>
#include <rex/system/xmemory.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <fstream>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

REXCVAR_DEFINE_BOOL(nfsmw_plugins, false, "Mods",
                    "Cargar plugins binarios nativos x64 (.asi / .dll) desde data/scripts/ y data/plugins/. "
                    "Desactivado por defecto y desactivado automaticamente en Modo Seguro")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);

namespace nfsmw::plugins {
namespace {

struct LoadedPlugin {
  std::filesystem::path path;
#ifdef _WIN32
  HMODULE module = nullptr;
#endif
  ReliftedPluginShutdownFn shutdown = nullptr;
};

struct RegisteredCallback {
  ReliftedFrameCallback fn = nullptr;
  void* user_data = nullptr;
};

std::mutex g_mutex;
std::vector<LoadedPlugin> g_plugins;
std::vector<RegisteredCallback> g_callbacks;
std::atomic<rex::Runtime*> g_runtime{nullptr};
std::atomic<bool> g_has_callbacks{false};
std::string g_edition_str;
std::string g_family_str;

rex::memory::Memory* GuestMemory() {
  auto* rt = g_runtime.load(std::memory_order_acquire);
  return rt ? rt->memory() : nullptr;
}

bool CheckRange(rex::memory::Memory* m, uint32_t addr, uint32_t size, bool require_write) {
  if (!m || size == 0 || addr < 0x10000u || uint64_t(addr) + size > 0xFFFFFFFFull) {
    return false;
  }
  auto* heap = m->LookupHeap(addr);
  if (!heap || m->LookupHeap(addr + size - 1u) != heap) {
    return false;
  }
  uint32_t prot = 0;
  if (!heap->QueryProtect(addr, &prot)) {
    return false;
  }
  const uint32_t needed = require_write ? rex::memory::kMemoryProtectWrite : rex::memory::kMemoryProtectRead;
  return (prot & needed) != 0;
}

uint8_t* ApiGuestMemBase() {
  auto* m = GuestMemory();
  return m ? m->virtual_membase() : nullptr;
}

bool ApiIsGuestMemoryWritable(uint32_t addr, uint32_t size) {
  return CheckRange(GuestMemory(), addr, size, true);
}

bool ApiReadU8(uint32_t addr, uint8_t* out) {
  auto* m = GuestMemory();
  if (!out || !CheckRange(m, addr, 1, false)) return false;
  *out = *(m->virtual_membase() + addr);
  return true;
}

bool ApiReadU16(uint32_t addr, uint16_t* out) {
  auto* m = GuestMemory();
  if (!out || !CheckRange(m, addr, 2, false)) return false;
  uint16_t raw = 0;
  std::memcpy(&raw, m->virtual_membase() + addr, 2);
  *out = __builtin_bswap16(raw);
  return true;
}

bool ApiReadU32(uint32_t addr, uint32_t* out) {
  auto* m = GuestMemory();
  if (!out || !CheckRange(m, addr, 4, false)) return false;
  uint32_t raw = 0;
  std::memcpy(&raw, m->virtual_membase() + addr, 4);
  *out = __builtin_bswap32(raw);
  return true;
}

bool ApiReadF32(uint32_t addr, float* out) {
  uint32_t bits = 0;
  if (!out || !ApiReadU32(addr, &bits)) return false;
  std::memcpy(out, &bits, 4);
  return true;
}

bool ApiWriteU8(uint32_t addr, uint8_t v) {
  auto* m = GuestMemory();
  if (!CheckRange(m, addr, 1, true)) return false;
  *(m->virtual_membase() + addr) = v;
  return true;
}

bool ApiWriteU16(uint32_t addr, uint16_t v) {
  auto* m = GuestMemory();
  if (!CheckRange(m, addr, 2, true)) return false;
  const uint16_t be = __builtin_bswap16(v);
  std::memcpy(m->virtual_membase() + addr, &be, 2);
  return true;
}

bool ApiWriteU32(uint32_t addr, uint32_t v) {
  auto* m = GuestMemory();
  if (!CheckRange(m, addr, 4, true)) return false;
  const uint32_t be = __builtin_bswap32(v);
  std::memcpy(m->virtual_membase() + addr, &be, 4);
  return true;
}

bool ApiWriteF32(uint32_t addr, float v) {
  uint32_t bits = 0;
  std::memcpy(&bits, &v, 4);
  return ApiWriteU32(addr, bits);
}

bool ApiReadBytes(uint32_t addr, void* dst, uint32_t size) {
  auto* m = GuestMemory();
  if (!dst || !CheckRange(m, addr, size, false)) return false;
  std::memcpy(dst, m->virtual_membase() + addr, size);
  return true;
}

bool ApiWriteBytes(uint32_t addr, const void* src, uint32_t size) {
  auto* m = GuestMemory();
  if (!src || !CheckRange(m, addr, size, true)) return false;
  std::memcpy(m->virtual_membase() + addr, src, size);
  return true;
}

bool ApiGetCvar(const char* name, char* buffer, uint32_t buffer_size) {
  if (!name || !buffer || buffer_size == 0) return false;
  if (rex::cvar::GetFlagInfo(name) == nullptr) return false;
  const std::string val = rex::cvar::GetFlagByName(name);
  const size_t copy_len = std::min<size_t>(val.size(), buffer_size - 1u);
  std::memcpy(buffer, val.data(), copy_len);
  buffer[copy_len] = '\0';
  return true;
}

bool ApiSetCvar(const char* name, const char* value) {
  if (!name || !value) return false;
  if (rex::cvar::GetFlagInfo(name) == nullptr) return false;
  return rex::cvar::SetFlagByName(name, value);
}

void ApiLogInfo(const char* tag, const char* message) {
  REXLOG_INFO("[plugin:{}] {}", tag ? tag : "mod", message ? message : "");
}

void ApiLogWarn(const char* tag, const char* message) {
  REXLOG_WARN("[plugin:{}] {}", tag ? tag : "mod", message ? message : "");
}

void ApiLogError(const char* tag, const char* message) {
  REXLOG_ERROR("[plugin:{}] {}", tag ? tag : "mod", message ? message : "");
}

void* ApiGetGuestFunction(uint32_t guest_addr) {
  auto* rt = g_runtime.load(std::memory_order_acquire);
  if (!rt || !rt->function_dispatcher()) return nullptr;
  return reinterpret_cast<void*>(rt->function_dispatcher()->GetFunction(guest_addr));
}

bool ApiSetGuestFunction(uint32_t guest_addr, void* host_fn) {
  auto* rt = g_runtime.load(std::memory_order_acquire);
  if (!rt || !rt->function_dispatcher() || !host_fn) return false;
  return rt->function_dispatcher()->SetFunction(guest_addr, reinterpret_cast<PPCFunc*>(host_fn));
}

bool ApiRegisterFrameCallback(ReliftedFrameCallback callback, void* user_data) {
  if (!callback) return false;
  std::lock_guard<std::mutex> lock(g_mutex);
  g_callbacks.push_back({callback, user_data});
  g_has_callbacks.store(true, std::memory_order_release);
  return true;
}

ReliftedPluginAPI BuildApi() {
  g_edition_str = nfsmw::edicion::Propia();
  g_family_str = nfsmw::edicion::Familia(g_edition_str);
  ReliftedPluginAPI api{};
  api.abi_version = RELIFTED_PLUGIN_API_VERSION;
  api.struct_size = sizeof(ReliftedPluginAPI);
  api.edition = g_edition_str.c_str();
  api.edition_family = g_family_str.c_str();
  api.host_version = "0.2.0-relifted";
  api.GuestMemBase = &ApiGuestMemBase;
  api.IsGuestMemoryWritable = &ApiIsGuestMemoryWritable;
  api.ReadU8 = &ApiReadU8;
  api.ReadU16 = &ApiReadU16;
  api.ReadU32 = &ApiReadU32;
  api.ReadF32 = &ApiReadF32;
  api.WriteU8 = &ApiWriteU8;
  api.WriteU16 = &ApiWriteU16;
  api.WriteU32 = &ApiWriteU32;
  api.WriteF32 = &ApiWriteF32;
  api.ReadBytes = &ApiReadBytes;
  api.WriteBytes = &ApiWriteBytes;
  api.GetCvar = &ApiGetCvar;
  api.SetCvar = &ApiSetCvar;
  api.LogInfo = &ApiLogInfo;
  api.LogWarn = &ApiLogWarn;
  api.LogError = &ApiLogError;
  api.GetGuestFunction = &ApiGetGuestFunction;
  api.SetGuestFunction = &ApiSetGuestFunction;
  api.RegisterFrameCallback = &ApiRegisterFrameCallback;
  return api;
}

std::string LowerExt(const std::filesystem::path& p) {
  std::string ext = p.extension().string();
  std::transform(ext.begin(), ext.end(), ext.begin(),
                 [](unsigned char c) { return char(std::tolower(c)); });
  return ext;
}

}  // namespace

PeArch InspectPeArchitecture(const std::filesystem::path& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return PeArch::kInvalid;
  uint8_t dos[64] = {};
  if (!in.read(reinterpret_cast<char*>(dos), sizeof(dos))) return PeArch::kInvalid;
  if (dos[0] != 'M' || dos[1] != 'Z') return PeArch::kInvalid;
  uint32_t pe_offset = 0;
  std::memcpy(&pe_offset, dos + 0x3C, 4);
  if (pe_offset < sizeof(dos) || pe_offset > 0x100000u) return PeArch::kInvalid;
  in.seekg(std::streamoff(pe_offset), std::ios::beg);
  uint8_t nt[6] = {};
  if (!in.read(reinterpret_cast<char*>(nt), sizeof(nt))) return PeArch::kInvalid;
  if (nt[0] != 'P' || nt[1] != 'E' || nt[2] != 0 || nt[3] != 0) return PeArch::kInvalid;
  uint16_t machine = 0;
  std::memcpy(&machine, nt + 4, 2);
  if (machine == 0x8664u) return PeArch::kX64_64;
  if (machine == 0x014Cu) return PeArch::kX86_32;
  return PeArch::kOther;
}

size_t LoadAll(rex::Runtime* runtime) {
  g_runtime.store(runtime, std::memory_order_release);
  if (!REXCVAR_GET(nfsmw_plugins)) {
    return 0;
  }
#ifndef _WIN32
  REXLOG_INFO("[plugins] native Windows x64 plugin loader is Windows-only");
  return 0;
#else
  const auto exe_dir = rex::filesystem::GetExecutableFolder();
  if (exe_dir.empty()) return 0;

  std::vector<std::filesystem::path> candidates;
  std::error_code ec;
  const std::pair<std::filesystem::path, bool> dirs[] = {
      {exe_dir / "scripts", false},  // *.asi
      {exe_dir / "plugins", true},   // *.asi and *.dll
  };
  for (const auto& [dir, allow_dll] : dirs) {
    if (!std::filesystem::is_directory(dir, ec)) continue;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
      if (ec) break;
      if (!entry.is_regular_file(ec)) continue;
      const std::string ext = LowerExt(entry.path());
      if (ext == ".asi" || (allow_dll && ext == ".dll")) {
        candidates.push_back(entry.path());
      }
    }
  }
  std::sort(candidates.begin(), candidates.end());
  if (candidates.empty()) {
    REXLOG_INFO("[plugins] nfsmw_plugins enabled, no .asi/.dll plugins found in scripts/ or plugins/");
    return 0;
  }

  static ReliftedPluginAPI s_api = BuildApi();
  size_t loaded_now = 0;
  for (const auto& path : candidates) {
    const PeArch arch = InspectPeArchitecture(path);
    if (arch == PeArch::kX86_32) {
      REXLOG_WARN(
          "[plugins] skipping 32-bit x86 binary '{}' (likely a legacy PC speed.exe .asi mod; "
          "Most Wanted ReLifted requires x64 plugins built against relifted_plugin_api.h)",
          rex::path_to_utf8(path.filename()));
      continue;
    }
    if (arch != PeArch::kX64_64) {
      REXLOG_WARN("[plugins] skipping '{}' (not a valid Windows x64 PE DLL/ASI)",
                  rex::path_to_utf8(path.filename()));
      continue;
    }
    HMODULE mod = ::LoadLibraryW(path.c_str());
    if (!mod) {
      REXLOG_ERROR("[plugins] LoadLibraryW failed for '{}' (Win32 error {})",
                   rex::path_to_utf8(path.filename()), ::GetLastError());
      continue;
    }
    auto init_fn = reinterpret_cast<ReliftedPluginInitFn>(::GetProcAddress(mod, "ReliftedPluginInit"));
    if (init_fn) {
      if (!init_fn(&s_api)) {
        REXLOG_WARN("[plugins] '{}' returned false from ReliftedPluginInit; unloading",
                    rex::path_to_utf8(path.filename()));
        ::FreeLibrary(mod);
        continue;
      }
    }
    auto frame_fn =
        reinterpret_cast<ReliftedPluginOnFrameFn>(::GetProcAddress(mod, "ReliftedPluginOnFrame"));
    if (frame_fn) {
      ApiRegisterFrameCallback(
          [](uint64_t frame_index, void* ud) { reinterpret_cast<ReliftedPluginOnFrameFn>(ud)(frame_index); },
          reinterpret_cast<void*>(frame_fn));
    }
    auto shutdown_fn =
        reinterpret_cast<ReliftedPluginShutdownFn>(::GetProcAddress(mod, "ReliftedPluginShutdown"));
    {
      std::lock_guard<std::mutex> lock(g_mutex);
      g_plugins.push_back({path, mod, shutdown_fn});
    }
    ++loaded_now;
    REXLOG_INFO("[plugins] loaded x64 plugin '{}'{}", rex::path_to_utf8(path.filename()),
                init_fn ? " (ReliftedPluginAPI v1)" : " (DllMain)");
  }
  return loaded_now;
#endif
}

void TickFrame(uint64_t frame_index) {
  if (!g_has_callbacks.load(std::memory_order_acquire)) return;
  std::vector<RegisteredCallback> snapshot;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    snapshot = g_callbacks;
  }
  for (const auto& cb : snapshot) {
    if (cb.fn) cb.fn(frame_index, cb.user_data);
  }
}

void ShutdownAll() {
  std::vector<LoadedPlugin> plugins_to_free;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_callbacks.clear();
    g_has_callbacks.store(false, std::memory_order_release);
    plugins_to_free.swap(g_plugins);
  }
  for (auto it = plugins_to_free.rbegin(); it != plugins_to_free.rend(); ++it) {
    if (it->shutdown) {
      it->shutdown();
    }
#ifdef _WIN32
    if (it->module) {
      ::FreeLibrary(it->module);
    }
#endif
  }
  g_runtime.store(nullptr, std::memory_order_release);
}

size_t LoadedCount() {
  std::lock_guard<std::mutex> lock(g_mutex);
  return g_plugins.size();
}

}  // namespace nfsmw::plugins
