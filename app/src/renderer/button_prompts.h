// nfsmw - dynamic on-screen button prompt replacement (Keyboard+Mouse / Xbox / PlayStation).
//
// Identifies NFS:MW's 32x32 DXT5 Xbox 360 controller prompt textures at upload time by hashing the
// untiled, endian-swapped mip 0 bytes (1024 bytes, FNV-1a 64-bit). When the active prompt style is
// Keyboard+Mouse or PlayStation, synthesizes crisp 128x128 RGBA8 icons with a full mipmap pyramid
// reading live keybind_* / mando_mapa settings and menu-vs-driving context. When Xbox (original) is
// active, leaves the game's original Xbox 360 textures untouched while still tracking them for
// instant live hot-swap on device switches.

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nfsmw::renderer {

enum class PromptStyle : uint8_t {
  kXbox = 0,         // Original Xbox 360 icons (untouched)
  kKeyboard = 1,     // Keyboard & Mouse keycaps / mouse icons (reads live keybind_*)
  kPlayStation = 2,  // PlayStation DualShock / DualSense icons
};

enum class PromptButton : uint8_t {
  kNone = 0,
  kA,
  kB,
  kX,
  kY,
  kLB,
  kRB,
  kLT,
  kRT,
  kStart,
  kBack,
  kGuide,
  kR3,
  kDpad,
  kDpadUp,
  kDpadDown,
  kDpadLeft,
  kDpadRight,
  kDpadUpDown,
  kDpadLeftRight,
  kLStick,
  kLStickUp,
  kLStickDown,
  kLStickLeftRight,
  kRStick,
  kRStickUp,
  kRStickDown,
};

struct PromptTexture {
  uint32_t width = 0;
  uint32_t height = 0;
  // Tightly packed RGBA8 mip levels from width x height down to 1x1.
  std::vector<std::vector<uint8_t>> mips;
};

namespace button_prompts {

// Registers live cvar notifications for nfsmw_iconos_botones and keybind_* / mando_mapa.
void Initialize();

// O(1) pre-filter before hashing mip 0: true only for 32x32 2D DXT5 textures when prompts aren't off.
bool IsCandidate(uint32_t width, uint32_t height, bool is_dxt5);

// FNV-1a 64-bit hash of the untiled, endian-swapped mip 0 bytes.
uint64_t HashMip0(const uint8_t* data, size_t bytes);

// Identifies a known NFS:MW controller prompt texture from its mip-0 hash.
PromptButton Match(uint64_t mip0_hash);

// Currently active prompt style (after applying nfsmw_iconos_botones / env overrides).
PromptStyle ActiveStyle();

// Monotonic generation counter incremented whenever the active style, input context
// (menu vs driving while on keyboard), or relevant bindings change. Checked cheaply
// in TextureCache so prompt textures hot-swap immediately without restarting.
uint32_t Generation();

// Returns a cached 128x128 RGBA8 replacement texture (with full mip chain) for `button`
// in the currently active style, or nullptr when the game's original Xbox 360 art should be kept.
const PromptTexture* GetReplacement(PromptButton button);

// Debug name for logging.
const char* ButtonName(PromptButton button);

}  // namespace button_prompts

}  // namespace nfsmw::renderer
