#pragma once
#include <atomic>
#include <cstdint>
#include <string_view>

namespace nfsmw::renderer::display {

struct Size {
  uint32_t width = 0;
  uint32_t height = 0;
};

// Best verified internal resolution for a PC monitor when "automatico" is selected.
// 4K remains opt-in so first launch stays fast and artifact-free across GPUs.
constexpr Size ResolveAutoInternalResolution(uint32_t monitor_w, uint32_t monitor_h) {
  (void)monitor_w;
  if (monitor_h >= 1440) return {2560, 1440};
  if (monitor_h >= 1080) return {1920, 1080};
  if (monitor_h >= 900) return {1600, 900};
  if (monitor_h > 0) return {1280, 720};
  return {1920, 1080};
}

// Width at a common height of 720. A render resolution (including 4K) never
// determines display shape. A wider projection requires a wider client area.
// "auto" adapts to the client window aspect up to 32:9 while driving, keeping
// 16:9 monitors at exact 16:9 and menus/HUD at 16:9 everywhere.
constexpr uint32_t AspectWidth(uint32_t w, uint32_t h, std::string_view selected, bool driving) {
  if (!driving || !h || uint64_t(w) * 9 <= uint64_t(h) * 16) return 1280;
  const uint32_t limit =
      (selected == "auto" || selected == "32:9") ? 2560 : selected == "21:9" ? 1720 : 1280;
  const auto available = (uint64_t(w) * 720 + h / 2) / h;
  return available < limit ? uint32_t(available) : limit;
}

// Only the depth-disabled sprite pass draws the instruments. The same
// shader with depth testing also draws objects in the world.
constexpr bool IsHud(uint64_t vertex_shader, bool depth_test) {
  return vertex_shader == 0x4BEFC35E0247719DULL && !depth_test;
}
constexpr float HorizontalScale(uint32_t width) { return 1280.f / width; }

// The UI thread publishes one coherent size. The render thread latches it at
// the swap boundary so all draws and the presenter use the same projection.
inline std::atomic<uint64_t> client_size{0};
inline std::atomic<uint64_t> monitor_size{0};
inline uint32_t aspect_width = 1280;
inline bool driving = false;
inline void Resize(uint32_t w, uint32_t h) {
  client_size.store((uint64_t(w) << 32) | h, std::memory_order_relaxed);
}
inline void SetMonitorSize(uint32_t w, uint32_t h) {
  monitor_size.store((uint64_t(w) << 32) | h, std::memory_order_relaxed);
}
inline Size MonitorSize() {
  const auto s = monitor_size.load(std::memory_order_relaxed);
  return {uint32_t(s >> 32), uint32_t(s)};
}
inline void NextFrame(std::string_view selected, bool in_game) {
  const auto size = client_size.load(std::memory_order_relaxed);
  driving = in_game;
  aspect_width = AspectWidth(uint32_t(size >> 32), uint32_t(size), selected, driving);
}
}  // namespace nfsmw::renderer::display
