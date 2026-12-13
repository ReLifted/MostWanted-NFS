/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2025 Ben Vanik. All rights reserved.                             *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 *
 * @modified    Tom Clay, 2026 - Adapted for ReXGlue runtime
 */

#include <algorithm>
#include <vector>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/ui/vulkan/immediate_drawer.h>
#include <rex/ui/vulkan/presenter.h>
#include <rex/ui/vulkan/provider.h>

REXCVAR_DEFINE_BOOL(vulkan_validation_enabled, false, "UI/Vulkan",
                    "Enable Vulkan validation layers")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

REXCVAR_DEFINE_INT32(vulkan_device, -1, "UI/Vulkan", "Vulkan device index (-1 for auto selection)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

REXCVAR_DEFINE_BOOL(vulkan_prefer_geometry_shader, true, "UI/Vulkan",
                    "Prefer physical devices supporting geometryShader when auto-selecting")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(
    vulkan_prefer_fragment_stores_and_atomics, true, "UI/Vulkan",
    "Prefer physical devices supporting fragmentStoresAndAtomics when auto-selecting")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(vulkan_prefer_vertex_pipeline_stores_and_atomics, true, "UI/Vulkan",
                    "Prefer physical devices supporting vertexPipelineStoresAndAtomics when "
                    "auto-selecting")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(vulkan_prefer_fill_mode_non_solid, true, "UI/Vulkan",
                    "Prefer physical devices supporting fillModeNonSolid when auto-selecting")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace rex {
namespace ui {
namespace vulkan {

static std::vector<std::string> device_labels;
const std::vector<std::string>& VulkanProvider::DeviceLabels() { return device_labels; }

std::unique_ptr<VulkanProvider> VulkanProvider::Create(const bool with_gpu_emulation,
                                                       const bool with_presentation) {
  std::unique_ptr<VulkanProvider> provider(new VulkanProvider());

  provider->vulkan_instance_ =
      VulkanInstance::Create(with_presentation, REXCVAR_GET(vulkan_validation_enabled));
  if (!provider->vulkan_instance_) {
    return nullptr;
  }

  std::vector<VkPhysicalDevice> physical_devices;
  provider->vulkan_instance_->EnumeratePhysicalDevices(physical_devices);

  if (physical_devices.empty()) {
    REXLOG_WARN("No Vulkan physical devices available");
    return nullptr;
  }

  const VulkanInstance::Functions& ifn = provider->vulkan_instance_->functions();

  auto device_type_name = [](VkPhysicalDeviceType type) -> const char* {
    switch (type) {
      case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
        return "Discrete GPU";
      case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
        return "Integrated GPU";
      case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:
        return "Virtual GPU";
      case VK_PHYSICAL_DEVICE_TYPE_CPU:
        return "CPU";
      default:
        return "Other";
    }
  };
  auto device_vram_mb = [&](VkPhysicalDevice dev) -> uint64_t {
    VkPhysicalDeviceMemoryProperties mem_props = {};
    ifn.vkGetPhysicalDeviceMemoryProperties(dev, &mem_props);
    uint64_t total = 0;
    for (uint32_t h = 0; h < mem_props.memoryHeapCount; ++h) {
      if (mem_props.memoryHeaps[h].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) {
        total += mem_props.memoryHeaps[h].size;
      }
    }
    return total >> 20;
  };

  REXLOG_WARN(
      "Available Vulkan physical devices (use the 'vulkan_device' "
      "configuration variable to force a specific device):");
  device_labels.clear();
  for (size_t physical_device_index = 0; physical_device_index < physical_devices.size();
       ++physical_device_index) {
    VkPhysicalDeviceProperties physical_device_properties = {};
    ifn.vkGetPhysicalDeviceProperties(physical_devices[physical_device_index],
                                      &physical_device_properties);
    const uint32_t api = physical_device_properties.apiVersion;
    const auto version = physical_device_properties.driverVersion;
    const auto vendor = physical_device_properties.vendorID;
    std::string driver;
    if (vendor == 0x10DE) {
      driver = std::to_string(version >> 22) + "." + std::to_string((version >> 14) & 255) +
               "." + std::to_string((version >> 6) & 255) + "." + std::to_string(version & 63);
    } else if (vendor == 0x8086) {
      driver = std::to_string(version >> 14) + "." + std::to_string(version & 16383);
    } else {
      driver = std::to_string(VK_VERSION_MAJOR(version)) + "." + std::to_string(VK_VERSION_MINOR(version)) +
               "." + std::to_string(VK_VERSION_PATCH(version));
    }
    device_labels.push_back(std::string(physical_device_properties.deviceName) + "  /  " +
        std::to_string(device_vram_mb(physical_devices[physical_device_index])) + " MiB  /  Vulkan " +
        std::to_string(VK_API_VERSION_MAJOR(api)) + "." + std::to_string(VK_API_VERSION_MINOR(api)) +
        "  /  Driver " + driver);
    REXLOG_WARN("* {}: {} [{}] (Vulkan {}.{}.{}, VRAM {} MB, vendor 0x{:04X}, device 0x{:04X})",
                physical_device_index, physical_device_properties.deviceName,
                device_type_name(physical_device_properties.deviceType),
                VK_API_VERSION_MAJOR(api), VK_API_VERSION_MINOR(api), VK_API_VERSION_PATCH(api),
                device_vram_mb(physical_devices[physical_device_index]),
                physical_device_properties.vendorID, physical_device_properties.deviceID);
  }

  const int32_t requested_device = REXCVAR_GET(vulkan_device);
  if (requested_device >= 0) {
    if (uint32_t(requested_device) < physical_devices.size()) {
      REXLOG_INFO("Attempting forced Vulkan device index {}", requested_device);
      provider->vulkan_device_ = VulkanDevice::CreateIfSupported(
          provider->vulkan_instance_.get(), physical_devices[requested_device],
          with_gpu_emulation, with_presentation);
      if (!provider->vulkan_device_) {
        REXLOG_WARN("Forced Vulkan device index {} failed initialization; falling back to auto selection",
                    requested_device);
      }
    } else {
      REXLOG_WARN("Forced Vulkan device index {} is out of range ({} device(s)); falling back to auto selection",
                  requested_device, physical_devices.size());
    }
  }

  if (!provider->vulkan_device_) {
    std::vector<VkPhysicalDevice> physical_devices_ordered = physical_devices;
    bool prefer_geometry_shader = REXCVAR_GET(vulkan_prefer_geometry_shader);
    bool prefer_fragment_stores = REXCVAR_GET(vulkan_prefer_fragment_stores_and_atomics);
    bool prefer_vertex_stores = REXCVAR_GET(vulkan_prefer_vertex_pipeline_stores_and_atomics);
    bool prefer_fill_mode_non_solid = REXCVAR_GET(vulkan_prefer_fill_mode_non_solid);
    if (physical_devices.size() > 1) {
      struct PhysicalDeviceScore {
        VkPhysicalDevice physical_device;
        uint32_t type_priority;
        uint32_t feature_score;
        uint64_t vram_mb;
      };
      std::vector<PhysicalDeviceScore> scored_devices;
      scored_devices.reserve(physical_devices.size());
      for (const VkPhysicalDevice physical_device : physical_devices) {
        VkPhysicalDeviceProperties props = {};
        ifn.vkGetPhysicalDeviceProperties(physical_device, &props);
        uint32_t type_priority = 0;
        switch (props.deviceType) {
          case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
            type_priority = 3;
            break;
          case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
            type_priority = 2;
            break;
          case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:
            type_priority = 1;
            break;
          default:
            type_priority = 0;
            break;
        }
        VkPhysicalDeviceFeatures supported_features = {};
        ifn.vkGetPhysicalDeviceFeatures(physical_device, &supported_features);
        uint32_t score = 0;
        if (with_gpu_emulation) {
          if (prefer_geometry_shader && supported_features.geometryShader) {
            ++score;
          }
          if (prefer_fragment_stores && supported_features.fragmentStoresAndAtomics) {
            ++score;
          }
          if (prefer_vertex_stores && supported_features.vertexPipelineStoresAndAtomics) {
            ++score;
          }
          if (prefer_fill_mode_non_solid && supported_features.fillModeNonSolid) {
            ++score;
          }
        }
        scored_devices.push_back(
            {physical_device, type_priority, score, device_vram_mb(physical_device)});
      }

      std::stable_sort(scored_devices.begin(), scored_devices.end(),
                       [](const PhysicalDeviceScore& a, const PhysicalDeviceScore& b) {
                         if (a.type_priority != b.type_priority) {
                           return a.type_priority > b.type_priority;
                         }
                         if (a.feature_score != b.feature_score) {
                           return a.feature_score > b.feature_score;
                         }
                         return a.vram_mb > b.vram_mb;
                       });

      physical_devices_ordered.clear();
      physical_devices_ordered.reserve(scored_devices.size());
      for (const PhysicalDeviceScore& scored_device : scored_devices) {
        physical_devices_ordered.push_back(scored_device.physical_device);
      }
    }

    for (const VkPhysicalDevice physical_device : physical_devices_ordered) {
      provider->vulkan_device_ = VulkanDevice::CreateIfSupported(
          provider->vulkan_instance_.get(), physical_device, with_gpu_emulation, with_presentation);
      if (provider->vulkan_device_) {
        break;
      }
    }

    if (!provider->vulkan_device_) {
      REXLOG_WARN(
          "Couldn't choose a compatible Vulkan physical device or initialize a "
          "Vulkan logical device");
      return nullptr;
    }
  }

  if (with_presentation) {
    provider->ui_samplers_ = UISamplers::Create(provider->vulkan_device_.get());
    if (!provider->ui_samplers_) {
      return nullptr;
    }
  }

  return provider;
}

std::unique_ptr<Presenter> VulkanProvider::CreatePresenter(
    Presenter::HostGpuLossCallback host_gpu_loss_callback) {
  return VulkanPresenter::Create(host_gpu_loss_callback, vulkan_device(), ui_samplers());
}

std::unique_ptr<ImmediateDrawer> VulkanProvider::CreateImmediateDrawer() {
  return VulkanImmediateDrawer::Create(vulkan_device(), ui_samplers());
}

}  // namespace vulkan
}  // namespace ui
}  // namespace rex
