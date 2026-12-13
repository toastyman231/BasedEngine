#include "pch.h"
#include "graphics/vulkan/VulkanRenderTarget.h"

#include "Engine.h"
#include "graphics/vulkan/VulkanGraphicsContext.h"
#include "graphics/vulkan/VulkanGraphicsEngine.h"
#include "graphics/vulkan/VulkanSystemTexture.h"

namespace based
{
    void RenderTarget::BeginRender(std::optional<std::bitset<kMaxColorAttachments + 1>> clearFlags)
    {
        auto& GC = GetVulkanContext(Engine::Instance().GetRenderManager().GetGraphicsContext());
        auto& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());
        const bool bWasRendering = GC.IsInRenderPass();
        
        if (bWasRendering)
        {
            BASED_ASSERT(false, "TODO: pause render pass");
        }

        std::vector<vk::ImageMemoryBarrier2> vBarriers;
        vBarriers.resize(m_stNumColorAttachments + (m_hDepthStencilAttachment ? 1 : 0));
        
        for (size_t i = 0; i < m_stNumColorAttachments; ++i)
        {
            auto& hAttachment = m_aColorAttachments[i];
            GC.TransitionImage(hAttachment, vk::PipelineStageFlagBits2::eColorAttachmentOutput,
                vk::AccessFlagBits2::eColorAttachmentRead | vk::AccessFlagBits2::eColorAttachmentWrite,
                vk::ImageLayout::eAttachmentOptimal, eQueueType::kGraphics, vBarriers[i]);
        }

        if (m_hDepthStencilAttachment)
        {
            GC.TransitionImage(m_hDepthStencilAttachment, vk::PipelineStageFlagBits2::eEarlyFragmentTests,
                vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
                vk::ImageLayout::eAttachmentOptimal, eQueueType::kGraphics, vBarriers[m_stNumColorAttachments]);
        }

        vk::DependencyInfo dependencyInfo{};
        dependencyInfo
            .setImageMemoryBarrierCount(static_cast<uint32>(vBarriers.size()))
            .setPImageMemoryBarriers(vBarriers.data());
        GC.GetActiveGraphicsCB().pipelineBarrier2(&dependencyInfo);

        std::vector<vk::RenderingAttachmentInfo> vRenderInfo;
        vRenderInfo.resize(vBarriers.size());

        for (size_t i = 0; i < m_stNumColorAttachments; ++i)
        {
            const bool bShouldClear = clearFlags.has_value() && clearFlags.value()[i];
            auto& hAttachment = m_aColorAttachments[i];
            vk::RenderingAttachmentInfo& renderInfo = vRenderInfo[i];
            renderInfo
                .setImageView(*hAttachment->GetSystemTexture()->GetView())
                .setImageLayout(hAttachment->GetSystemTexture()->GetCurrentLayout())
                // It might be faster to use eDontCare for fullscreen passes
                .setLoadOp(bShouldClear ? vk::AttachmentLoadOp::eClear : vk::AttachmentLoadOp::eLoad)
                .setStoreOp(vk::AttachmentStoreOp::eStore)
                .clearValue
                    .setColor({ m_clearColor.r, m_clearColor.g, m_clearColor.b, m_clearColor.a });
        }

        if (m_hDepthStencilAttachment)
        {
            const bool bShouldClear = clearFlags.has_value() && clearFlags.value()[m_stNumColorAttachments];
            vk::RenderingAttachmentInfo& renderInfo = vRenderInfo[m_stNumColorAttachments];
            renderInfo
                .setImageView(*m_hDepthStencilAttachment->GetSystemTexture()->GetView())
                .setImageLayout(m_hDepthStencilAttachment->GetSystemTexture()->GetCurrentLayout())
                // It might be faster to use eDontCare for fullscreen passes
                .setLoadOp(bShouldClear ? vk::AttachmentLoadOp::eClear : vk::AttachmentLoadOp::eLoad)
                .setStoreOp(vk::AttachmentStoreOp::eStore)
                .clearValue
                    .setDepthStencil({ GE.IsReverseZ() ? 0.f : 1.f, 0});
        }

        if (bWasRendering)
        {
            BASED_ASSERT(false, "TODO: restart render pass");
        }
    }

    void RenderTarget::EndRender()
    {
        // Nothing to do here for now!
    }

    void RenderTarget::Clear()
    {
        
    }
}
