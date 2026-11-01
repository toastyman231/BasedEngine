#pragma once

#if defined(BASED_USE_VULKAN)
#include "vulkan/VulkanGraphicsContext.h"
namespace based
{
    using PlatformGraphicsContext = VulkanGraphicsContext;
}
#else
#error "You need to define a GraphicsContext for this platform!"
#endif
