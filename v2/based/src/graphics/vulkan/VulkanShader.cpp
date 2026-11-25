#include "pch.h"
#include "graphics/vulkan/VulkanShader.h"

#include "Engine.h"
#include "graphics/Helpers.h"
#include "graphics/vulkan/VulkanGraphicsEngine.h"

#include "graphics/ShaderReflection.h"
#include "graphics/vulkan/VulkanEnumMappings.h"

namespace based
{
    VulkanShader::VulkanShader(std::span<uint8> data, const ShaderReflection& reflection)
    {
        vk::ShaderModuleCreateInfo shaderModuleCI{};
        shaderModuleCI
            .setCodeSize(data.size())
            .setPCode(reinterpret_cast<const uint32*>(data.data()));

        auto& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());
        check(GE.GetDevice().createShaderModule(&shaderModuleCI, GE.GetAllocationCallbacks(), &m_ShaderModule));

        size_t nNumEntryPoints = reflection.m_vEntryPoints.size();
        m_ShaderStageCIs.reserve(nNumEntryPoints);

        for (const ShaderEntryPoint& entryPoint : reflection.m_vEntryPoints)
        {
            vk::PipelineShaderStageCreateInfo& shaderStageCI = m_ShaderStageCIs.emplace_back();
            shaderStageCI
                .setModule(m_ShaderModule)
                .setStage(VulkanShaderStageMap.map(entryPoint.m_nStage))
                .setPName(entryPoint.m_strName.c_str())
                .setPSpecializationInfo(nullptr);
        }
    }
}
