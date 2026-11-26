#pragma once

#include <vulkan/vulkan.hpp>

#include "../IPlatformShader.h"
#include "../../core/EnumMap.h"
#include "../Pipeline.h"

namespace based
{
    struct ShaderReflection;

    class VulkanShader final : public IPlatformShader, public NonCopyable
    {
        friend class Shader;
    public:

        const vk::ShaderModule& GetShaderModule() const { return m_ShaderModule; }

        bool IsProperlyInitialized() const override
        {
            return m_ShaderModule;
        }

    private:
        VulkanShader() = default;
        VulkanShader(std::span<uint8> data, const ShaderReflection& reflection);
        ~VulkanShader() = default;

        std::vector<vk::PipelineShaderStageCreateInfo> m_ShaderStageCIs;
        vk::ShaderModule m_ShaderModule = nullptr;
    };
}
