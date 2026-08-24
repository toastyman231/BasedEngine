#pragma once

#ifdef BASED_USE_VULKAN
#include "vulkan/VulkanGpuBuffer.h"
namespace based
{
    using PlatformGpuBuffer = VulkanGpuBuffer;
}
#undef BASED_HIDE_INCLUDE
#else
#error "You need to define a PlatformGpuBuffer for this platform!"
#endif