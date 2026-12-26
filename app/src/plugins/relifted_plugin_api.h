// Most Wanted ReLifted — Native x64 Plugin & .asi Loader ABI (v1)
//
// Standalone C11/C++ header for building native x64 .asi / .dll plugins for Most Wanted ReLifted.
// Place compiled x64 plugins in data/scripts/*.asi or data/plugins/*.dll and enable nfsmw_plugins = true.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define RELIFTED_PLUGIN_API_VERSION 1u

typedef void (*ReliftedFrameCallback)(uint64_t frame_index, void* user_data);

typedef struct ReliftedPluginAPI {
  uint32_t abi_version;
  uint32_t struct_size;

  // Build and edition identity (e.g. "eu", "es", "usa").
  const char* edition;
  const char* edition_family;
  const char* host_version;

  // Guest Xbox 360 memory access (all integer/float helpers convert host <-> big-endian).
  uint8_t* (*GuestMemBase)(void);
  bool (*IsGuestMemoryWritable)(uint32_t guest_addr, uint32_t size);
  bool (*ReadU8)(uint32_t guest_addr, uint8_t* out_value);
  bool (*ReadU16)(uint32_t guest_addr, uint16_t* out_value);
  bool (*ReadU32)(uint32_t guest_addr, uint32_t* out_value);
  bool (*ReadF32)(uint32_t guest_addr, float* out_value);
  bool (*WriteU8)(uint32_t guest_addr, uint8_t value);
  bool (*WriteU16)(uint32_t guest_addr, uint16_t value);
  bool (*WriteU32)(uint32_t guest_addr, uint32_t value);
  bool (*WriteF32)(uint32_t guest_addr, float value);
  bool (*ReadBytes)(uint32_t guest_addr, void* dst, uint32_t size);
  bool (*WriteBytes)(uint32_t guest_addr, const void* src, uint32_t size);

  // Live CVar configuration bridge.
  bool (*GetCvar)(const char* name, char* buffer, uint32_t buffer_size);
  bool (*SetCvar)(const char* name, const char* value);

  // Host logging bridge.
  void (*LogInfo)(const char* tag, const char* message);
  void (*LogWarn)(const char* tag, const char* message);
  void (*LogError)(const char* tag, const char* message);

  // Guest PowerPC recompiled function dispatch table (rex::runtime::FunctionDispatcher).
  // Host function signature matches PPCFunc: void (*)(PPCContext&, uint8_t* base).
  void* (*GetGuestFunction)(uint32_t guest_addr);
  bool (*SetGuestFunction)(uint32_t guest_addr, void* host_fn);

  // Registers a callback invoked once per rendered frame.
  bool (*RegisterFrameCallback)(ReliftedFrameCallback callback, void* user_data);
} ReliftedPluginAPI;

// Optional plugin exports:
//   extern "C" __declspec(dllexport) bool ReliftedPluginInit(const ReliftedPluginAPI* api);
//   extern "C" __declspec(dllexport) void ReliftedPluginOnFrame(uint64_t frame_index);
//   extern "C" __declspec(dllexport) void ReliftedPluginShutdown(void);
typedef bool (*ReliftedPluginInitFn)(const ReliftedPluginAPI* api);
typedef void (*ReliftedPluginOnFrameFn)(uint64_t frame_index);
typedef void (*ReliftedPluginShutdownFn)(void);

#ifdef __cplusplus
}
#endif
