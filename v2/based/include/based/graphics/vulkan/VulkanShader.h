#pragma once

#include <vulkan/vulkan.hpp>

#include "../IPlatformShader.h"

namespace based
{
    class VulkanShader final : public IPlatformShader, public NonCopyable
    {
        friend class Shader;
    public:

        bool IsProperlyInitialized() const override
        {
            return m_ShaderModule;
        }

    private:
        VulkanShader() = default;
        VulkanShader(std::span<uint8> data);
        ~VulkanShader() = default;

        std::vector<vk::PipelineShaderStageCreateInfo> m_ShaderStageCIs;
        vk::ShaderModule m_ShaderModule = nullptr;
    };
}
