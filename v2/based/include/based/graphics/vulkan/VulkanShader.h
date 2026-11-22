#pragma once

#include <vulkan/vulkan.hpp>

#include "../IPlatformShader.h"
#include "../../core/EnumMap.h"
#include "../Pipeline.h"

namespace based
{
    struct ShaderReflection;

    using ShaderStageMap = EnumMap<eShaderStage, vk::ShaderStageFlagBits, 14>;
    constexpr ShaderStageMap VulkanShaderStageMap{
        std::array{
            ShaderStageMap::Mapping{eShaderStage::kVertex, vk::ShaderStageFlagBits::eVertex},
            ShaderStageMap::Mapping{eShaderStage::kTessellationControl, vk::ShaderStageFlagBits::eTessellationControl},
            ShaderStageMap::Mapping{eShaderStage::kTessellationEvaluation, vk::ShaderStageFlagBits::eTessellationEvaluation},
            ShaderStageMap::Mapping{eShaderStage::kGeometry, vk::ShaderStageFlagBits::eGeometry},
            ShaderStageMap::Mapping{eShaderStage::kFragment, vk::ShaderStageFlagBits::eFragment},
            ShaderStageMap::Mapping{eShaderStage::kCompute, vk::ShaderStageFlagBits::eCompute},
            ShaderStageMap::Mapping{eShaderStage::kMesh, vk::ShaderStageFlagBits::eMeshEXT},
            ShaderStageMap::Mapping{eShaderStage::kTask, vk::ShaderStageFlagBits::eTaskEXT},
            ShaderStageMap::Mapping{eShaderStage::kRayGen, vk::ShaderStageFlagBits::eRaygenKHR},
            ShaderStageMap::Mapping{eShaderStage::kAnyHit, vk::ShaderStageFlagBits::eAnyHitKHR},
            ShaderStageMap::Mapping{eShaderStage::kClosestHit, vk::ShaderStageFlagBits::eClosestHitKHR},
            ShaderStageMap::Mapping{eShaderStage::kMiss, vk::ShaderStageFlagBits::eMissKHR},
            ShaderStageMap::Mapping{eShaderStage::kIntersection, vk::ShaderStageFlagBits::eIntersectionKHR},
            ShaderStageMap::Mapping{eShaderStage::kCallable, vk::ShaderStageFlagBits::eCallableKHR}
        }
    };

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
        VulkanShader(std::span<uint8> data, const ShaderReflection& reflection);
        ~VulkanShader() = default;

        std::vector<vk::PipelineShaderStageCreateInfo> m_ShaderStageCIs;
        vk::ShaderModule m_ShaderModule = nullptr;
    };
}
