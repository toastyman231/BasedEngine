#pragma once

#include <vulkan/vulkan.hpp>

namespace based
{
    class TimelineSemaphore final
    {
        friend class VulkanGraphicsEngine;
        
        uint64 m_nTimelineValue = 0;
        vk::Semaphore m_Semaphore = nullptr;
    };
}
