#include "pch.h"
#include "graphics/vulkan/VulkanGraphicsContext.h"

#include "Engine.h"
#include "core/Defer.h"
#include "graphics/GpuBuffer.h"
#include "graphics/Helpers.h"
#include "graphics/IGpuBuffer.h"
#include "graphics/RenderManager.h"
#include "graphics/vulkan/VulkanEnumMappings.h"
#include "graphics/vulkan/VulkanGraphicsEngine.h"
#include "graphics/vulkan/VulkanPoolAllocator.h"
#include "memory/MemoryPoolHeader.h"

namespace based
{
    static vk::CommandBufferBeginInfo g_cbBeginInfo{};
    
    void VulkanGraphicsContext::Initialize()
    {
        if (m_bInitialized)
        {
            BASED_WARN("Trying to initialize a GraphicsContext a second time!");
            return;
        }

        VulkanGraphicsEngine& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());

        {
            AllocatorScope ac(ePoolIdentifier::kPersistentPool);

            m_vGraphicsBuffers.reserve(kInitialBufferListSize);
            m_vComputeBuffers.reserve(kInitialBufferListSize);
            m_vTransferBuffers.reserve(kInitialBufferListSize);
        }

        const uint32 nGraphicsFamilyIndex = GE.GetGraphicsQueueFamilyIndex();
        const uint32 nComputeFamilyIndex = GE.GetComputeQueueFamilyIndex();
        const uint32 nTransferFamilyIndex = GE.GetTransferQueueFamilyIndex();

        vk::CommandPoolCreateInfo graphicsCommandPoolCI{};
        graphicsCommandPoolCI
            .setFlags(vk::CommandPoolCreateFlagBits::eResetCommandBuffer)
            .setQueueFamilyIndex(nGraphicsFamilyIndex);
        check(GE.GetDevice().createCommandPool(&graphicsCommandPoolCI,
            VulkanGraphicsEngine::GetAllocationCallbacks(), &m_GraphicsCommandPool));
        
        if (nComputeFamilyIndex == nGraphicsFamilyIndex)
        {
            m_ComputeCommandPool = m_GraphicsCommandPool;
        } else
        {
            vk::CommandPoolCreateInfo computeCommandPoolCI{};
            computeCommandPoolCI
                .setFlags(vk::CommandPoolCreateFlagBits::eResetCommandBuffer)
                .setQueueFamilyIndex(nComputeFamilyIndex);
            check(GE.GetDevice().createCommandPool(&computeCommandPoolCI,
                VulkanGraphicsEngine::GetAllocationCallbacks(), &m_ComputeCommandPool));
        }

        if (nTransferFamilyIndex == nGraphicsFamilyIndex)
        {
            m_TransferCommandPool = m_GraphicsCommandPool;
        } else if (nTransferFamilyIndex == nComputeFamilyIndex)
        {
            m_TransferCommandPool = m_ComputeCommandPool;
        } else
        {
            vk::CommandPoolCreateInfo transferCommandPoolCI{};
            transferCommandPoolCI
                .setFlags(vk::CommandPoolCreateFlagBits::eResetCommandBuffer)
                .setQueueFamilyIndex(nTransferFamilyIndex);
            check(GE.GetDevice().createCommandPool(&transferCommandPoolCI,
                VulkanGraphicsEngine::GetAllocationCallbacks(), &m_TransferCommandPool));
        }

        m_bInitialized = true;
    }

    void VulkanGraphicsContext::BeginRender()
    {
        BASED_ASSERT(!m_bInRender, "Context is already rendering! You must EndRender first!");
        BASED_ASSERT(m_bInitialized, "You must initialize the context before rendering!");
        if (m_bInRender || !m_bInitialized) return;

        // Reset (or initialize) command buffers
        ResetCommandBuffers();

        // Assumes that the last EndRender call properly ended the active CB, so we need to
        // Begin the next available CB (in this case it's just the first one since we just Reset)
        g_cbBeginInfo.setFlags(vk::CommandBufferUsageFlagBits::eOneTimeSubmit);
        
        check(GetActiveGraphicsCB().begin(&g_cbBeginInfo));
        // Compute and transfer only begin once we actually request one of those operations

        m_bInRender = true;

        m_RenderState.PushInitialState();
    }

    void VulkanGraphicsContext::EndRender()
    {
        m_RenderState.Clear();
        m_bInRender = false;
    }

    void VulkanGraphicsContext::CopyBuffer(IGpuBuffer* pDest, IGpuBuffer* pSource, 
                                           uint32 stFirstElementIndex, size_t stNumElementsToCopy, bool bImmediateCopy)
    {
        BASED_ASSERT(pDest, "Do not copy to a null buffer!");
        if (!pDest) return;
        BASED_ASSERT(pSource, "Do not copy from a null buffer!");
        if (!pSource) return;

        BASED_ASSERT(pDest->IsCreated(), "The Buffer needs a valid address to copy to, so Create it first!");
        if (!pDest->IsCreated()) return;

        BASED_ASSERT(pSource->IsCreated(), "The Buffer needs valid memory to copy from, so Create it first!");
        if (!pSource->IsCreated()) return;

        BASED_ASSERT(pDest->GetElementSize() == pSource->GetElementSize(),
            "Size does not match between source and dest! Your buffers may be holding different sized elements!");
        if (pDest->GetElementSize() != pSource->GetElementSize()) return;

        BASED_ASSERT_FMT(stFirstElementIndex < pSource->GetNumElements(),
            "First element to copy, index {}, is outside source buffer with {} elements!",
            stFirstElementIndex, pSource->GetNumElements());
        if (stFirstElementIndex >= pSource->GetNumElements()) return;

        const size_t stNumElements =
            stNumElementsToCopy == kMaxBufferElements
                ? pSource->GetNumElements() - stFirstElementIndex
                : stNumElementsToCopy;

        const vk::DeviceSize stCopySize = stNumElements * pSource->GetElementSize();

        BASED_ASSERT_FMT(pDest->GetNumElements() >= stNumElements,
            "Destination buffer needs to have at least {} elements! Currently has {}.",
            stNumElements, pDest->GetNumElements());
        BASED_ASSERT_FMT(pSource->GetNumElements() >= stNumElements,
            "Source buffer needs to have at least {} elements! Currently has {}.",
            stNumElements, pSource->GetNumElements());
        if (pDest->GetNumElements() < stNumElements || pSource->GetNumElements() < stNumElements) return;
        
        VulkanGraphicsEngine& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());
        vk::CommandBuffer cb = nullptr;
        bool bCommandBufferNeedsClose = true;

        if (bImmediateCopy)
        {
            vk::CommandBufferAllocateInfo cbAllocInfo{};
            cbAllocInfo
                .setCommandPool(m_TransferCommandPool)
                .setCommandBufferCount(1);

            check(GE.GetDevice().allocateCommandBuffers(&cbAllocInfo, &cb));

            cb.begin(g_cbBeginInfo);
        } else
        {
            cb = GetActiveTransferCB();
        }

        DEFER
        {
            if (bImmediateCopy && bCommandBufferNeedsClose)
            {
                cb.end();
                GE.GetDevice().freeCommandBuffers(m_TransferCommandPool, cb);
            }
        };

        VulkanGpuBuffer* pDestVkBuffer = dynamic_cast<VulkanGpuBuffer*>(pDest);
        VulkanPoolAllocator* pDestAllocator = pDestVkBuffer->m_pOriginalAllocator;
        BASED_ASSERT(pDestAllocator, "No valid allocator found for buffer!");
        if (!pDestAllocator) return;

        VulkanGpuBuffer* pSourceVkBuffer = dynamic_cast<VulkanGpuBuffer*>(pSource);
        VulkanPoolAllocator* pSourceAllocator = pSourceVkBuffer->m_pOriginalAllocator;
        BASED_ASSERT(pSourceAllocator, "No valid allocator found for buffer!");
        if (!pSourceAllocator) return;

        TransitionBuffer(cb, pSourceVkBuffer, eQueueType::kTransfer,
            vk::PipelineStageFlagBits2::eTransfer, vk::AccessFlagBits2::eTransferRead);
        TransitionBuffer(cb, pSourceVkBuffer, eQueueType::kTransfer,
            vk::PipelineStageFlagBits2::eTransfer, vk::AccessFlagBits2::eTransferWrite);

        vk::BufferCopy vkBufferCopy{};
        vkBufferCopy
            .setSrcOffset(stFirstElementIndex * pSource->GetElementSize())
            .setDstOffset(0)
            .setSize(stCopySize);

        cb.copyBuffer(pSourceVkBuffer->GetBuffer(), pDestVkBuffer->GetBuffer(), vkBufferCopy);
        
        if (bImmediateCopy)
        {
            cb.end();

            vk::FenceCreateInfo fenceInfo{};
            vk::Fence fence = GE.GetDevice().createFence(fenceInfo);
            
            vk::SubmitInfo submitInfo{};
            submitInfo
                .setCommandBufferCount(1)
                .setCommandBuffers(cb);

            GE.SubmitTransfer(submitInfo, fence);

            check(GE.GetDevice().waitForFences(fence, vk::True, UINT64_MAX));

            GE.GetDevice().destroyFence(fence);
            GE.GetDevice().freeCommandBuffers(m_TransferCommandPool, cb);

            // To make sure DEFER doesn't try to close cb again
            bCommandBufferNeedsClose = false;
        }
    }

    void VulkanGraphicsContext::TransitionBuffer(vk::CommandBuffer& cb, VulkanGpuBuffer* pBuffer, eQueueType nNextQueue,
                                                 vk::PipelineStageFlags2 nNextStage, vk::AccessFlags2 nNextAccess)
    {
        BASED_ASSERT(pBuffer, "Do not transition a null buffer!");
        if (!pBuffer) return;

        VulkanGraphicsEngine& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());

        if (pBuffer->m_nCurrentQueueType == eQueueType::kNone)
        {
            // No previous GPU access to synchronize.
            // Establish the tracked state for this first use.
            pBuffer->m_nCurrentQueueType = nNextQueue;
            pBuffer->m_nCurrentStage = nNextStage;
            pBuffer->m_nCurrentAccess = nNextAccess;
            return;
        }

        uint32 nSrcQueueFamily = GE.GetQueueFamilyIndexForType(pBuffer->m_nCurrentQueueType);
        uint32 nDstQueueFamily = GE.GetQueueFamilyIndexForType(nNextQueue);

        if (pBuffer->m_nCurrentQueueType == nNextQueue)
        {
            if (DoesBufferNeedTransition(pBuffer, nNextAccess))
            {
                // Same queue, just need to emit a memory barrier
            
                vk::BufferMemoryBarrier2 barrier{};
                barrier
                    .setSrcStageMask(pBuffer->m_nCurrentStage)
                    .setDstStageMask(nNextStage)
                    .setSrcAccessMask(pBuffer->m_nCurrentAccess)
                    .setDstAccessMask(nNextAccess)
                    .setSrcQueueFamilyIndex(vk::QueueFamilyIgnored)
                    .setDstQueueFamilyIndex(vk::QueueFamilyIgnored)
                    .setBuffer(pBuffer->GetBuffer())
                    .setOffset(0)
                    .setSize(vk::WholeSize);

                vk::DependencyInfo dependencyInfo{};
                dependencyInfo
                    .setBufferMemoryBarrierCount(1)
                    .setPBufferMemoryBarriers(&barrier);

                cb.pipelineBarrier2(&dependencyInfo);
            }
        } else if (pBuffer->m_nCurrentQueueType != nNextQueue && nSrcQueueFamily == nDstQueueFamily)
        {
            // Different queues, same families, so we need to make sure the src queue is done before using it
            // on the dst queue, but no need to transfer ownership between families

            // TODO: Should Split, instead of Submit here. To support multithreading, would be better to record all
            // the CBs on this thread, keep them in order, then at the sync point submit them all at once with
            // barriers in between

            // No barrier needed, the submit will create a timeline semaphore dependency

        } else if (pBuffer->m_nCurrentQueueType != nNextQueue && nSrcQueueFamily != nDstQueueFamily)
        {
            // Different queues, different families. Must transfer ownership and acquire on new queue.

            // Release and acquire must occur here, since this is the only place we know both src and dest queues.
            // We also need timeline ordering like above, since once this queue takes it the other queue can't use it.
        } else
        {
            // I'm not sure what situation would land us here, but I don't think it's a good one
            BASED_ASSERT(false, "How did we get here?");
        }

        pBuffer->m_nCurrentQueueType = nNextQueue;
        pBuffer->m_nCurrentStage = nNextStage;
        pBuffer->m_nCurrentAccess = nNextAccess;
    }

    bool VulkanGraphicsContext::DoesBufferNeedTransition(const VulkanGpuBuffer* pBuffer, vk::AccessFlags2 nNextAccess)
    {
        if (pBuffer->m_nCurrentAccess == vk::AccessFlagBits2::eNone)
        {
            return false;
        }

        constexpr vk::AccessFlags2 nWriteMask =
            vk::AccessFlagBits2::eShaderStorageWrite |
            vk::AccessFlagBits2::eTransferWrite |
            vk::AccessFlagBits2::eColorAttachmentWrite |
            vk::AccessFlagBits2::eDepthStencilAttachmentWrite |
            vk::AccessFlagBits2::eHostWrite |
            vk::AccessFlagBits2::eMemoryWrite;

        return (pBuffer->m_nCurrentAccess & nWriteMask) || (nNextAccess & nWriteMask);
    }

    void VulkanGraphicsContext::TransitionImage(Handle<Texture>& hTexture,
        vk::PipelineStageFlags2 nNextStage, vk::AccessFlags2 nNextAccess, vk::ImageLayout nNextLayout,
        eQueueType nNextQueue, vk::ImageMemoryBarrier2& outBarrier, vk::CommandBuffer* pCB /*= nullptr*/)
    {
        BASED_ASSERT(hTexture, "Do not transition a null texture!");
        if (!hTexture) return;

        BASED_ASSERT(nNextQueue != eQueueType::kNone, "Do not try to pass off to no queue!");
        if (nNextQueue == eQueueType::kNone) return;

        VulkanSystemTexture* pSysTex = hTexture->GetSystemTexture();
        BASED_ASSERT(pSysTex, "Do not transition a null texture!");
        if (!pSysTex) return;

        if (pSysTex->m_nCurrentQueueType == eQueueType::kNone)
        {
            // Prevent us doing more work than necessary kNone queue will never equal nNextQueue
            pSysTex->m_nCurrentQueueType = nNextQueue;
        }

        VulkanGraphicsEngine& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());

        uint32 nSrcQueueFamily = GE.GetQueueFamilyIndexForType(pSysTex->m_nCurrentQueueType);
        uint32 nDstQueueFamily = GE.GetQueueFamilyIndexForType(nNextQueue);

        const bool bQueueChanged = pSysTex->m_nCurrentQueueType != nNextQueue;
        const bool bFamilyChanged = nSrcQueueFamily != nDstQueueFamily;
        const bool bNeedsBarrier = pSysTex->m_nCurrentLayout != nNextLayout || DoesImageNeedTransition(pSysTex, nNextAccess);

        if (!bQueueChanged)
        {
            if (bNeedsBarrier)
            {
                // Same queue, so we can just emit the barrier
                outBarrier
                    .setSrcStageMask(pSysTex->m_nCurrentStage)
                    .setDstStageMask(nNextStage)
                    .setSrcAccessMask(pSysTex->m_nCurrentAccess)
                    .setDstAccessMask(nNextAccess)
                    .setSrcQueueFamilyIndex(vk::QueueFamilyIgnored)
                    .setDstQueueFamilyIndex(vk::QueueFamilyIgnored)
                    .setOldLayout(pSysTex->m_nCurrentLayout)
                    .setNewLayout(nNextLayout)
                    .setImage(*pSysTex->m_pImage)
                    .subresourceRange
                        .setAspectMask(VulkanSystemTexture::GetImageAspectFromFlags(hTexture->GetFlags()))
                        .setLevelCount(vk::RemainingMipLevels)
                        .setLayerCount(vk::RemainingArrayLayers);
            }
        } else if (!bFamilyChanged)
        {
            // Different queues, same family. Needs timeline semaphore ordering, plus a barrier to transition layout.
            // Barrier is only necessary if layouts differ.
        } else
        {
            // Different queues, different family. Must release and acquire, which will also transition layout.
            // Also needs timeline ordering.
        }

        if (pCB)
        {
            vk::DependencyInfo dependencyInfo{};
            dependencyInfo.setImageMemoryBarrierCount(1).setPImageMemoryBarriers(&outBarrier);
            pCB->pipelineBarrier2(&dependencyInfo);
        }

        pSysTex->m_nCurrentStage = nNextStage;
        pSysTex->m_nCurrentAccess = nNextAccess;
        pSysTex->m_nCurrentLayout = nNextLayout;
        pSysTex->m_nCurrentQueueType = nNextQueue;
    }

    bool VulkanGraphicsContext::DoesImageNeedTransition(const VulkanSystemTexture* pSysTex, vk::AccessFlags2 nNextAccess)
    {
        if (pSysTex->m_nCurrentAccess == vk::AccessFlagBits2::eNone)
        {
            return false;
        }

        constexpr vk::AccessFlags2 nWriteMask =
            vk::AccessFlagBits2::eShaderStorageWrite |
            vk::AccessFlagBits2::eTransferWrite |
            vk::AccessFlagBits2::eColorAttachmentWrite |
            vk::AccessFlagBits2::eDepthStencilAttachmentWrite |
            vk::AccessFlagBits2::eHostWrite |
            vk::AccessFlagBits2::eMemoryWrite;

        return (pSysTex->m_nCurrentAccess & nWriteMask) || (nNextAccess & nWriteMask);
    }

    void VulkanGraphicsContext::SetViewport(const Viewport& viewport)
    {
        vk::Viewport vp = {viewport.x, viewport.y, viewport.width, viewport.height, viewport.minDepth, viewport.maxDepth};
        GetActiveGraphicsCB().setViewportWithCount(1, &vp);
    }
    
    void VulkanGraphicsContext::SetScissor(const Rect& scissor)
    {
        vk::Rect2D rect = {{scissor.x, scissor.y}, {scissor.width, scissor.height}};
        GetActiveGraphicsCB().setScissorWithCount(1, &rect);
    }
    
    void VulkanGraphicsContext::SetStencilReference(uint32 nRef)
    {
        GetActiveGraphicsCB().setStencilReference(vk::StencilFaceFlagBits::eFrontAndBack, nRef);
    }
    
    void VulkanGraphicsContext::SetPrimitiveType(ePrimitiveType nPrimitiveType)
    {
        GetActiveGraphicsCB().setPrimitiveTopology(VulkanPrimitiveTypeMap.map(nPrimitiveType));
    }
    
    void VulkanGraphicsContext::SetEnableDepthTest(bool bEnable)
    {
        GetActiveGraphicsCB().setDepthTestEnable(bEnable);
    }
    
    void VulkanGraphicsContext::SetCullMode(eCullMode nCullMode)
    {
        GetActiveGraphicsCB().setCullMode(VulkanCullModeMap.map(nCullMode));
    }
    
    void VulkanGraphicsContext::SetEnableDepthWrites(bool bEnable)
    {
        GetActiveGraphicsCB().setDepthWriteEnable(bEnable);
    }
    
    void VulkanGraphicsContext::SetDepthCompareOp(eCompareOperation nCompareOp)
    {
        GetActiveGraphicsCB().setDepthCompareOp(VulkanCompareOpMap.map(nCompareOp));
    }
    
    void VulkanGraphicsContext::SetEnableStencilTest(bool bEnable)
    {
        GetActiveGraphicsCB().setStencilTestEnable(bEnable);
    }

    void VulkanGraphicsContext::SetStencilOp(const std::pair<std::array<eStencilOp, 3>, eCompareOperation>& stencilOp)
    {
        GetActiveGraphicsCB().setStencilOp(
            vk::StencilFaceFlagBits::eFrontAndBack,
            VulkanStencilOpMap.map(stencilOp.first[0]),
            VulkanStencilOpMap.map(stencilOp.first[1]),
            VulkanStencilOpMap.map(stencilOp.first[2]),
            VulkanCompareOpMap.map(stencilOp.second));
    }

    void VulkanGraphicsContext::SetEnableDepthBias(bool bEnable)
    {
        GetActiveGraphicsCB().setDepthBiasEnable(bEnable);
    }
    
    void VulkanGraphicsContext::SetDepthBias(const std::array<float, 3>& depthBias)
    {
        GetActiveGraphicsCB().setDepthBias(depthBias[0], depthBias[1], depthBias[2]);
    }
    
    void VulkanGraphicsContext::SetFrontFace(eFrontFace nFrontFace)
    {
        GetActiveGraphicsCB().setFrontFace(VulkanFrontFaceMap.map(nFrontFace));
    }
    
    void VulkanGraphicsContext::SetBlendMode(eBlendMode nBlendMode)
    {
        m_nCurrentBlendMode = nBlendMode;
        // Blend mode is not dynamic state (yet) so we store it here for future draws to reference
    }

    void VulkanGraphicsContext::SetPolygonMode(ePolygonMode nPolygonMode)
    {
        m_nCurrentPolygonMode = nPolygonMode;
        // Polygon mode is not dynamic state (yet) so we store it here for future draws to reference
    }

    vk::CommandBuffer& VulkanGraphicsContext::GetActiveComputeCB()
    {
        VulkanGraphicsEngine& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());
        
        if (m_nActiveComputeCBIndex >= m_vComputeBuffers.size())
        {
            const size_t nOldSize = m_vComputeBuffers.size();

            m_vComputeBuffers.resize(nOldSize + 1);

            vk::CommandBufferAllocateInfo cbAllocInfo{};
            cbAllocInfo
                .setCommandPool(m_ComputeCommandPool)
                .setCommandBufferCount(1);

            check(GE.GetDevice().allocateCommandBuffers(&cbAllocInfo, m_vComputeBuffers.data() + nOldSize));

            m_nActiveComputeCBIndex = nOldSize;
        }
        
        vk::CommandBuffer& cb = m_vComputeBuffers[m_nActiveComputeCBIndex];
        if (!m_bRecordingCompute)
        {
            g_cbBeginInfo.setFlags(vk::CommandBufferUsageFlagBits::eOneTimeSubmit);
            check(cb.begin(&g_cbBeginInfo));
            m_bRecordingCompute = true;
        }

        return cb;
    }

    vk::CommandBuffer& VulkanGraphicsContext::GetActiveTransferCB()
    {
        VulkanGraphicsEngine& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());
        
        if (m_nActiveTransferCBIndex >= m_vTransferBuffers.size())
        {
            const size_t nOldSize = m_vTransferBuffers.size();

            m_vTransferBuffers.resize(nOldSize + 1);

            vk::CommandBufferAllocateInfo cbAllocInfo{};
            cbAllocInfo
                .setCommandPool(m_TransferCommandPool)
                .setCommandBufferCount(1);

            check(GE.GetDevice().allocateCommandBuffers(&cbAllocInfo, m_vTransferBuffers.data() + nOldSize));

            m_nActiveTransferCBIndex = nOldSize;
        }
        
        vk::CommandBuffer& cb = m_vTransferBuffers[m_nActiveTransferCBIndex];
        if (!m_bRecordingTransfers)
        {
            g_cbBeginInfo.setFlags(vk::CommandBufferUsageFlagBits::eOneTimeSubmit);
            check(cb.begin(&g_cbBeginInfo));
            m_bRecordingTransfers = true;
        }

        return cb;
    }

    void VulkanGraphicsContext::ResetCommandBuffers()
    {
        VulkanGraphicsEngine& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());
        
        if (m_vGraphicsBuffers.empty())
        {
            m_vGraphicsBuffers.resize(1);
            
            vk::CommandBufferAllocateInfo cbAllocInfo{};
            cbAllocInfo
                .setCommandPool(m_GraphicsCommandPool)
                .setCommandBufferCount(1);
            check(GE.GetDevice().allocateCommandBuffers(&cbAllocInfo, m_vGraphicsBuffers.data()));
        } else
        {
            GE.GetDevice().resetCommandPool(m_GraphicsCommandPool);
        }
        m_nActiveGraphicsCBIndex = 0;

        // Compute and Transfer CBs get allocated lazily when you request them, so we can skip setup here

        if (!m_vComputeBuffers.empty())
        {
            GE.GetDevice().resetCommandPool(m_ComputeCommandPool);
        }
        m_nActiveComputeCBIndex = 0;

        if (m_vTransferBuffers.empty())
        {
            GE.GetDevice().resetCommandPool(m_TransferCommandPool);
        }
        m_nActiveTransferCBIndex = 0;
    }

    void VulkanGraphicsContext::StartRenderPass(const BeginRenderInfo& renderInfo)
    {
        GetActiveGraphicsCB().beginRendering(renderInfo.m_renderInfo);
        m_bInRenderPass = true;
    }
    
    void VulkanGraphicsContext::StopCurrentRenderPass()
    {
        GetActiveGraphicsCB().endRendering();
        m_bInRenderPass = false;
    }
    
    void VulkanGraphicsContext::ResumeRenderPass(const BeginRenderInfo& renderInfo)
    {
        // We don't want to clear twice, so we make a copy and change eClear load ops to eLoad
        vk::RenderingInfo renderingInfo = renderInfo.m_renderInfo;
        
        // Copy color attachments.
        std::vector<vk::RenderingAttachmentInfo> colorAttachments(
            renderingInfo.pColorAttachments,
            renderingInfo.pColorAttachments + renderingInfo.colorAttachmentCount
        );

        for (auto& attachment : colorAttachments)
        {
            if (attachment.loadOp == vk::AttachmentLoadOp::eClear)
                attachment.loadOp = vk::AttachmentLoadOp::eLoad;
        }

        renderingInfo.pColorAttachments = colorAttachments.data();

        // Copy depth attachment.
        vk::RenderingAttachmentInfo depthAttachment;

        if (renderingInfo.pDepthAttachment)
        {
            depthAttachment = *renderingInfo.pDepthAttachment;

            if (depthAttachment.loadOp == vk::AttachmentLoadOp::eClear)
                depthAttachment.loadOp = vk::AttachmentLoadOp::eLoad;

            renderingInfo.pDepthAttachment = &depthAttachment;
        }

        // Copy stencil attachment.
        vk::RenderingAttachmentInfo stencilAttachment;

        if (renderingInfo.pStencilAttachment)
        {
            stencilAttachment = *renderingInfo.pStencilAttachment;

            if (stencilAttachment.loadOp == vk::AttachmentLoadOp::eClear)
                stencilAttachment.loadOp = vk::AttachmentLoadOp::eLoad;

            renderingInfo.pStencilAttachment = &stencilAttachment;
        }
        
        GetActiveGraphicsCB().beginRendering(renderingInfo);
        m_bInRenderPass = true;
    }

    VulkanGraphicsContext& GetVulkanContext(IGraphicsContext& gc)
    {
        return dynamic_cast<VulkanGraphicsContext&>(
                Engine::Instance().GetRenderManager().GetGraphicsContext());
    }
}
