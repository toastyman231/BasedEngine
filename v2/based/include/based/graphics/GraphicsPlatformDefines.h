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

#if defined(BASED_USE_VULKAN)
#include "vulkan/VulkanGraphicsContext.h"
namespace based
{
    using PlatformGraphicsContext = VulkanGraphicsContext;
}
#else
#error "You need to define a GraphicsContext for this platform!"
#endif

#ifdef BASED_USE_VULKAN
#include "vulkan/VulkanSystemTexture.h"
namespace based
{
    using SystemTexture = VulkanSystemTexture;
}
#else
#error "You need to define a SystemTexture for this platform!"
#endif

#ifdef BASED_USE_VULKAN
#include "vulkan/VulkanShader.h"
namespace based
{
    using PlatformShader = VulkanShader;
}
#else
#error "You need to define a PlatformShader for this platform!"
#endif