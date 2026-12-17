#pragma once

#include <vulkan/vulkan.hpp>

#include "../../core/Handle.h"
#include "../../graphics/GraphicsContext.h"
#include "../../memory/MemoryPoolHeader.h"
#include "../GraphicsPlatformDefines.h"

namespace based
{
    struct BeginRenderInfo final
    {
        vk::RenderingInfo m_renderInfo;
    };
    
    // The graphics context will be double buffered, so nothing inside it needs to be.
    // They only need to be able to survive until the frame is done rendering.
    class VulkanGraphicsContext final : public IGraphicsContext, public MemoryPoolPrivateAccess
    {
        static constexpr size_t kInitialBufferListSize = 10;
    public:
        VulkanGraphicsContext() = default;
        ~VulkanGraphicsContext() override = default;

        void Initialize() override;
        void BeginRender() override;
        void EndRender() override;

        // Assumes that the destination buffer is already properly sized to handle however many elements you're copying
        void CopyBuffer(IGpuBuffer* pDest, IGpuBuffer* pSource, uint32 stFirstElementIndex = 0,
            size_t stNumElementsToCopy = kMaxBufferElements, bool bImmediateCopy = false) override;

        void TransitionBuffer(vk::CommandBuffer& cb, VulkanGpuBuffer* pBuffer, eQueueType nNextQueue,
            vk::PipelineStageFlags2 nNextStage, vk::AccessFlags2 nNextAccess);
        static bool DoesBufferNeedTransition(const VulkanGpuBuffer* pBuffer, vk::AccessFlags2 nNextAccess);

        // If pCB is passed, the barrier will be emitted immediately, otherwise it will simply be written into
        // outBarrier, and the caller can use that to batch many transitions together.
        void TransitionImage(Handle<Texture>& hTexture, vk::PipelineStageFlags2 nNextStage,
            vk::AccessFlags2 nNextAccess, vk::ImageLayout nNextLayout, eQueueType nNextQueue,
            vk::ImageMemoryBarrier2& outBarrier, vk::CommandBuffer* pCB = nullptr);
        static bool DoesImageNeedTransition(const VulkanSystemTexture* pSysTex, vk::AccessFlags2 nNextAccess);

        void SetViewport(const Viewport& viewport) override;
        void SetScissor(const Rect& scissor) override;
        void SetStencilReference(uint32 nRef) override;
        void SetPrimitiveType(ePrimitiveType nPrimitiveType) override;
        void SetEnableDepthTest(bool bEnable) override;
        void SetCullMode(eCullMode nCullMode) override;
        void SetEnableDepthWrites(bool bEnable) override;
        void SetDepthCompareOp(eCompareOperation nCompareOp) override;
        void SetEnableStencilTest(bool bEnable) override;
        void SetStencilOp(const std::pair<std::array<eStencilOp, 3>, eCompareOperation>& stencilOp) override;
        void SetEnableDepthBias(bool bEnable) override;
        void SetDepthBias(const std::array<float, 3>& depthBias) override;
        void SetFrontFace(eFrontFace nFrontFace) override;
        void SetBlendMode(eBlendMode nBlendMode) override;
        void SetPolygonMode(ePolygonMode nPolygonMode) override;

        // Valid as long as you call it after BeginRender
        vk::CommandBuffer& GetActiveGraphicsCB() { return m_vGraphicsBuffers[m_nActiveGraphicsCBIndex]; }
        vk::CommandBuffer& GetActiveComputeCB();
        vk::CommandBuffer& GetActiveTransferCB();

    private:
        void ResetCommandBuffers();

        void StartRenderPass(const BeginRenderInfo& renderInfo) override;
        void StopCurrentRenderPass() override;
        void ResumeRenderPass(const BeginRenderInfo& renderInfo) override;
        
        std::vector<vk::CommandBuffer> m_vGraphicsBuffers;
        std::vector<vk::CommandBuffer> m_vComputeBuffers;
        std::vector<vk::CommandBuffer> m_vTransferBuffers;
        
        vk::CommandPool m_GraphicsCommandPool = nullptr;
        vk::CommandPool m_ComputeCommandPool = nullptr;
        vk::CommandPool m_TransferCommandPool = nullptr;

        size_t m_nActiveGraphicsCBIndex = 0;
        size_t m_nActiveComputeCBIndex = 0;
        size_t m_nActiveTransferCBIndex = 0;

        eBlendMode m_nCurrentBlendMode = eBlendMode::kOpaque;
        ePolygonMode m_nCurrentPolygonMode = ePolygonMode::kFill;
        bool m_bRecordingTransfers = false;
        bool m_bRecordingCompute = false;
    };

    VulkanGraphicsContext& GetVulkanContext(IGraphicsContext& gc);
}
