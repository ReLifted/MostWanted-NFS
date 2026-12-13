#pragma once
#include <atomic>
#include <cstdint>

namespace nfsmw::renderer::live {
// Latest sample from the Vulkan thread. Read independently by the UI.
inline std::atomic<uint64_t> cpu_ns{}, gpu_ns{}, interval_ns{};
inline std::atomic<uint32_t> width{}, height{};
}  // namespace nfsmw::renderer::live
