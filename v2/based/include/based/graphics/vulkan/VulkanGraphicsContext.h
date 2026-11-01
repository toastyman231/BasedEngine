#pragma once

#include "../../graphics/GraphicsContext.h"
#include "../../memory/MemoryPoolHeader.h"

#include <vulkan/vulkan.hpp>

namespace based
{
    class VulkanGpuBuffer;
    enum class eQueueType : uint8;

    class TimelineSemaphore final
    {
        friend class VulkanGraphicsContext;
        
        uint64 m_nTimelineValue = 0;
        vk::Semaphore m_Semaphore = nullptr;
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

        // Assumes that the destination buffer is already properly sized to handle however many elements you're copying
        void CopyBuffer(IGpuBuffer* pDest, IGpuBuffer* pSource, uint32 stFirstElementIndex = 0,
            size_t stNumElementsToCopy = kMaxBufferElements, bool bImmediateCopy = false) override;

        void TransitionBuffer(vk::CommandBuffer& cb, VulkanGpuBuffer* pBuffer, eQueueType nNextQueue,
            vk::PipelineStageFlags2 nNextStage, vk::AccessFlags2 nNextAccess);
        static bool DoesBufferNeedTransition(const VulkanGpuBuffer* pBuffer, vk::AccessFlags2 nNextAccess);

        // Valid as long as you call it after BeginRender
        vk::CommandBuffer& GetActiveGraphicsCB() { return m_vGraphicsBuffers[m_nActiveGraphicsCBIndex]; }
        vk::CommandBuffer& GetActiveComputeCB();
        vk::CommandBuffer& GetActiveTransferCB();

    private:
        static void SetTimelineValue(TimelineSemaphore& semaphore, uint64 nValue);
        void ResetCommandBuffers();

        std::vector<vk::CommandBuffer> m_vGraphicsBuffers;
        std::vector<vk::CommandBuffer> m_vComputeBuffers;
        std::vector<vk::CommandBuffer> m_vTransferBuffers;
        
        TimelineSemaphore m_GraphicsTimelineSemaphore;
        TimelineSemaphore m_ComputeTimelineSemaphore;
        TimelineSemaphore m_TransferTimelineSemaphore;
        
        vk::CommandPool m_GraphicsCommandPool = nullptr;
        vk::CommandPool m_ComputeCommandPool = nullptr;
        vk::CommandPool m_TransferCommandPool = nullptr;

        size_t m_nActiveGraphicsCBIndex = 0;
        size_t m_nActiveComputeCBIndex = 0;
        size_t m_nActiveTransferCBIndex = 0;
        
        bool m_bRecordingTransfers = false;
        bool m_bRecordingCompute = false;
    };

    VulkanGraphicsContext& GetVulkanContext(IGraphicsContext& gc);
}
