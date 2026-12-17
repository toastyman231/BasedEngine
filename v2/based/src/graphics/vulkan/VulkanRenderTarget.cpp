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

        BASED_ASSERT(GC.IsRendering(), "There is no active rendering context!");
        if (!GC.IsRendering()) return;
        
        if (bWasRendering)
        {
            GC.SuspendCurrentRenderPass();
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

        if (bWasRendering)
        {
            GC.ResumeCurrentRenderPass();
        }

        if (m_bBeginRenderInfoDirty || (clearFlags.has_value() && clearFlags.value() != m_lastClearFlags))
        {
            m_vRenderInfo.resize(vBarriers.size());
            Vec2 minArea = Vec2(99999); // Probably won't ever have a RT this size... right?
            uint32 nMinLayers = 100; // 100 layer texture... scary...

            for (size_t i = 0; i < m_stNumColorAttachments; ++i)
            {
                const bool bShouldClear = clearFlags.has_value() && clearFlags.value()[i];
                auto& hAttachment = m_aColorAttachments[i];
                vk::RenderingAttachmentInfo& renderInfo = m_vRenderInfo[i];
                renderInfo
                    .setImageView(*hAttachment->GetSystemTexture()->GetView())
                    .setImageLayout(hAttachment->GetSystemTexture()->GetCurrentLayout())
                    // It might be faster to use eDontCare for fullscreen passes
                    .setLoadOp(bShouldClear ? vk::AttachmentLoadOp::eClear : vk::AttachmentLoadOp::eLoad)
                    .setStoreOp(vk::AttachmentStoreOp::eStore)
                    .clearValue
                        .setColor({ m_clearColor.r, m_clearColor.g, m_clearColor.b, m_clearColor.a });

                minArea.x = std::min(minArea.x, GetSize(i).x);
                minArea.y = std::min(minArea.y, GetSize(i).y);
                nMinLayers = std::min(nMinLayers, hAttachment->GetLayers());
            }

            if (m_hDepthStencilAttachment)
            {
                const bool bShouldClear = clearFlags.has_value() && clearFlags.value()[m_stNumColorAttachments];
                vk::RenderingAttachmentInfo& renderInfo = m_vRenderInfo[m_stNumColorAttachments];
                renderInfo
                    .setImageView(*m_hDepthStencilAttachment->GetSystemTexture()->GetView())
                    .setImageLayout(m_hDepthStencilAttachment->GetSystemTexture()->GetCurrentLayout())
                    // It might be faster to use eDontCare for fullscreen passes
                    .setLoadOp(bShouldClear ? vk::AttachmentLoadOp::eClear : vk::AttachmentLoadOp::eLoad)
                    .setStoreOp(vk::AttachmentStoreOp::eStore)
                    .clearValue
                        .setDepthStencil({ GE.IsReverseZ() ? 0.f : 1.f, 0});

                minArea.x = std::min(minArea.x, GetDepthStencilSize().x);
                minArea.y = std::min(minArea.y, GetDepthStencilSize().y);
                nMinLayers = std::min(nMinLayers, m_hDepthStencilAttachment->GetLayers());
            }

            auto& renderingInfo = m_CachedBeginRenderInfo.m_renderInfo;
            renderingInfo
                .setRenderArea(vk::Rect2D(vk::Offset2D{},
                    vk::Extent2D(static_cast<uint32>(minArea.x), static_cast<uint32>(minArea.y))))
                .setLayerCount(nMinLayers)
                .setColorAttachmentCount(static_cast<uint32>(m_stNumColorAttachments))
                .setPColorAttachments(m_vRenderInfo.data())
                .setPDepthAttachment(m_hDepthStencilAttachment ? &m_vRenderInfo[m_stNumColorAttachments] : nullptr);

            m_bBeginRenderInfoDirty = false;
            m_lastClearFlags = clearFlags.has_value() ? clearFlags.value() : m_lastClearFlags;
        }

        GC.BeginRenderPass(m_CachedBeginRenderInfo);

        auto& renderState = GC.GetRenderState();
        renderState.PushMarker();
        renderState.SetViewport({0, 0, GetSize().x, GetSize().y});
        renderState.SetScissor({0, 0, static_cast<uint32>(ceil(GetSize().x)), static_cast<uint32>(ceil(GetSize().y))});
    }

    void RenderTarget::EndRender()
    {
        auto& GC = GetVulkanContext(Engine::Instance().GetRenderManager().GetGraphicsContext());
        GC.GetRenderState().PopToMarker();
        GC.EndRenderPass();
    }

    void RenderTarget::Clear()
    {
        auto& GC = GetVulkanContext(Engine::Instance().GetRenderManager().GetGraphicsContext());
        BASED_ASSERT(GC.IsRendering(), "There is no active rendering context!");
        if (!GC.IsRendering()) return;

        const bool bWasRendering = GC.IsInRenderPass();
        
        if (bWasRendering)
        {
            GC.SuspendCurrentRenderPass();
        }

        std::vector<vk::ImageMemoryBarrier2> vBarriers;
        vBarriers.resize(m_stNumColorAttachments + (m_hDepthStencilAttachment ? 1 : 0));
        
        for (size_t i = 0; i < m_stNumColorAttachments; ++i)
        {
            auto& hAttachment = m_aColorAttachments[i];
            GC.TransitionImage(hAttachment, vk::PipelineStageFlagBits2::eTransfer,
                vk::AccessFlagBits2::eTransferWrite, vk::ImageLayout::eTransferDstOptimal,
                eQueueType::kGraphics, vBarriers[i]);
        }

        if (m_hDepthStencilAttachment)
        {
            GC.TransitionImage(m_hDepthStencilAttachment, vk::PipelineStageFlagBits2::eTransfer,
                vk::AccessFlagBits2::eTransferWrite, vk::ImageLayout::eTransferDstOptimal,
                eQueueType::kGraphics, vBarriers[m_stNumColorAttachments]);
        }

        vk::DependencyInfo dependencyInfo{};
        dependencyInfo
            .setImageMemoryBarrierCount(static_cast<uint32>(vBarriers.size()))
            .setPImageMemoryBarriers(vBarriers.data());
        GC.GetActiveGraphicsCB().pipelineBarrier2(&dependencyInfo);

        vk::ClearColorValue color{m_clearColor.r, m_clearColor.g, m_clearColor.b, m_clearColor.a};

        for (size_t i = 0; i < m_stNumColorAttachments; ++i)
        {
            auto& hAttachment = m_aColorAttachments[i];
            vk::ImageSubresourceRange range{};
            range
                .setAspectMask(VulkanSystemTexture::GetImageAspectFromFlags(hAttachment->GetFlags()))
                .setLevelCount(vk::RemainingMipLevels)
                .setLayerCount(vk::RemainingArrayLayers);
            
            GC.GetActiveGraphicsCB().clearColorImage(*hAttachment->GetSystemTexture()->GetImage(),
                vk::ImageLayout::eTransferDstOptimal, &color, 1, &range);
        }

        if (m_hDepthStencilAttachment)
        {
            vk::ImageSubresourceRange range{};
            range
                .setAspectMask(VulkanSystemTexture::GetImageAspectFromFlags(m_hDepthStencilAttachment->GetFlags()))
                .setLevelCount(vk::RemainingMipLevels)
                .setLayerCount(vk::RemainingArrayLayers);
            
            GC.GetActiveGraphicsCB().clearColorImage(*m_hDepthStencilAttachment->GetSystemTexture()->GetImage(),
                vk::ImageLayout::eTransferDstOptimal, &color, 1, &range);
        }

        if (bWasRendering)
        {
            GC.ResumeCurrentRenderPass();
        }
    }
}
