#pragma once

#include "GraphicsPlatformDefines.h"

#ifdef BASED_USE_VULKAN
// Order matters only for types embedded by value: put the embedded type first.
#include "vulkan/VulkanGpuBuffer.h"
#include "vulkan/VulkanShader.h"
#include "vulkan/VulkanSystemTexture.h"
#include "vulkan/VulkanRenderTarget.h"
#include "vulkan/VulkanGraphicsContext.h"
#else
#error "You need to include your implementations for this platform!"
#endif