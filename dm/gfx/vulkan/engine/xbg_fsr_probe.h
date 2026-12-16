#pragma once

#include <cstdint>
#include <memory>
#include <vulkan/vulkan.h>

// Testprobe only. The caller must finish any render pass and synchronize the
// source for compute reads before record(). A returned Frame must remain alive
// until all GPU commands using its view have completed.
namespace xbg_fsr_probe {
struct Shared;
struct Frame;
using Context = std::shared_ptr<Shared>;
using Output = std::shared_ptr<Frame>;

Context create(VkPhysicalDevice physical, VkDevice device, const char **error);
Output record(const Context &context, VkCommandBuffer command,
              VkImageView source, uint32_t src_w, uint32_t src_h,
              uint32_t dst_w, uint32_t dst_h, float strength,
              const char **error);
VkImageView view(const Output &output);
}
