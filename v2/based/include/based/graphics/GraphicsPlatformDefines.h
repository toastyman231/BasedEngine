#pragma once

#ifdef BASED_USE_VULKAN
namespace based
{
    class VulkanGpuBuffer;
    class VulkanGraphicsContext;
    class VulkanSystemTexture;
    class VulkanShader;
    class VulkanRenderTarget;

    using PlatformGpuBuffer       = VulkanGpuBuffer;
    using PlatformGraphicsContext = VulkanGraphicsContext;
    using SystemTexture           = VulkanSystemTexture;
    using PlatformShader          = VulkanShader;
    using PlatformRenderTarget    = VulkanRenderTarget;
}
#else
#error "Unsupported platform: define the Platform* aliases"
#endif