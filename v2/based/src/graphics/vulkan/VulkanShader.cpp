#include "pch.h"
#include "graphics/vulkan/VulkanShader.h"

#include "Engine.h"
#include "graphics/Helpers.h"
#include "graphics/vulkan/VulkanGraphicsEngine.h"

#include <SPIRV-Reflect/spirv_reflect.h>

namespace based
{
    VulkanShader::VulkanShader(std::span<uint8> data)
    {
        vk::ShaderModuleCreateInfo shaderModuleCI{};
        shaderModuleCI
            .setCodeSize(data.size())
            .setPCode(reinterpret_cast<const uint32*>(data.data()));

        auto& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());
        check(GE.GetDevice().createShaderModule(&shaderModuleCI, GE.GetAllocationCallbacks(), &m_ShaderModule));

        SpvReflectShaderModule reflectModule;
        SpvReflectResult result = spvReflectCreateShaderModule(data.size(), data.data(), &reflectModule);
        BASED_ASSERT_FMT(result == SPV_REFLECT_RESULT_SUCCESS, "Error reflecting SPIR-V: {}", result);
        if (result != SPV_REFLECT_RESULT_SUCCESS) return;

        uint32 nNumEntryPoints = reflectModule.entry_point_count;
        m_ShaderStageCIs.reserve(nNumEntryPoints);

        for (uint32 i = 0; i < nNumEntryPoints; ++i)
        {
            const SpvReflectEntryPoint& entryPoint = reflectModule.entry_points[i];

            vk::PipelineShaderStageCreateInfo& shaderStageCI = m_ShaderStageCIs.emplace_back();
            shaderStageCI
                .setModule(m_ShaderModule)
                .setStage(static_cast<vk::ShaderStageFlagBits>(entryPoint.shader_stage))
                .setPName(entryPoint.name)
                .setPSpecializationInfo(nullptr);
        }
    }
}
