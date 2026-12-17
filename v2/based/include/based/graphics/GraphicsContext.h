#pragma once

#include "RenderState.h"
#include "../core/stdx.h"

namespace based
{
    class IGpuBuffer;
    struct BeginRenderInfo;
    enum class eQueueType : uint8;

    class IGraphicsContext : public NonCopyable
    {
    public:
        IGraphicsContext() = default;
        virtual ~IGraphicsContext() = default;

        static constexpr uint32 kMaxBufferElements = std::numeric_limits<uint32>::max();

        // Run once at thread startup
        virtual void Initialize() = 0;
        // Run once per frame before doing any rendering
        virtual void BeginRender() = 0;
        // Run once per frame after doing rendering
        virtual void EndRender() = 0;

        // Call to start a new render pass. If a render pass is already active, it will be saved and restored when this one ends.
        void BeginRenderPass(const BeginRenderInfo& renderInfo);
        // Call to end a render pass. The RenderInfo that was used to start the previous pass will be restored.
        void EndRenderPass();
        // Call to suspend current render pass without starting a new one.
        void SuspendCurrentRenderPass();
        // Call to resume previously suspended render pass.
        void ResumeCurrentRenderPass();

        RenderState& GetRenderState() { return m_RenderState; }
        // Apply render state (either directly if dynamic or store somewhere the pipeline cache can access it)
        virtual void SetViewport(const Viewport& viewport) = 0;
        virtual void SetScissor(const Rect& scissor) = 0;
        virtual void SetStencilReference(uint32 nRef) = 0;
        virtual void SetPrimitiveType(ePrimitiveType nPrimitiveType) = 0;
        virtual void SetEnableDepthTest(bool bEnable) = 0;
        virtual void SetCullMode(eCullMode nCullMode) = 0;
        virtual void SetEnableDepthWrites(bool bEnable) = 0;
        virtual void SetDepthCompareOp(eCompareOperation nCompareOp) = 0;
        virtual void SetEnableStencilTest(bool bEnable) = 0;
        virtual void SetStencilOp(const std::pair<std::array<eStencilOp, 3>, eCompareOperation>& stencilOp) = 0;
        virtual void SetEnableDepthBias(bool bEnable) = 0;
        virtual void SetDepthBias(const std::array<float, 3>& depthBias) = 0;
        virtual void SetFrontFace(eFrontFace nFrontFace) = 0;
        virtual void SetBlendMode(eBlendMode nBlendMode) = 0;
        virtual void SetPolygonMode(ePolygonMode nPolygonMode) = 0;

        /**
         * @param pDest Buffer to copy to
         * @param pSource Buffer to copy from
         * @param stFirstElementIndex Index of the element to start copying from (default 0)
         * @param stNumElementsToCopy Number of elements to copy (including the starting one) (default as many as possible)
         * @param bImmediateCopy Whether to submit a transfer command immediately, or allow it to sit in the async queue
         */
        virtual void CopyBuffer(
            IGpuBuffer* pDest, IGpuBuffer* pSource, uint32 stFirstElementIndex = 0,
            size_t stNumElementsToCopy = kMaxBufferElements, bool bImmediateCopy = false) = 0;

        bool IsInitialized() const { return m_bInitialized; }
        bool IsRendering() const { return m_bInRender; }
        bool IsInRenderPass() const { return m_bInRenderPass; }

    private:
        virtual void StartRenderPass(const BeginRenderInfo& renderInfo) = 0;
        virtual void StopCurrentRenderPass() = 0;
        virtual void ResumeRenderPass(const BeginRenderInfo& renderInfo) = 0;

    protected:
        RenderState m_RenderState;
        std_p::vector<BeginRenderInfo> m_RenderPassStack;
        bool m_bInRender = false;
        bool m_bInitialized = false;
        bool m_bInRenderPass = false;
    };
}
