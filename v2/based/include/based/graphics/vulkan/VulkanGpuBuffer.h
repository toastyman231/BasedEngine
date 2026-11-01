#pragma once

#include "../../memory/MemoryPoolHeader.h"
#include "../IGpuBuffer.h"

#include "VulkanGraphicsEngine.h"

#include <vulkan/vulkan.hpp>

namespace based
{
    class VulkanPoolAllocator;

    class VulkanGpuBuffer final : public IGpuBuffer, public MemoryPoolPrivateAccess
    {
        template <typename T, eBufferType kBufferType>
        friend class GpuBuffer;
        friend class VulkanGraphicsContext;
    public:

        static size_t GetAlignment(eBufferType nBufferType);

        // Don't call this directly, prefer GpuBuffer::Destroy
        void Destroy() override;
        ScopedMapping GetMapping(eBufferAccess nBufferAccess) override;

        const vk::Buffer& GetBuffer() const { return m_Buffer; }

    private:
        VulkanGpuBuffer() = default;
        ~VulkanGpuBuffer() override = default;

        bool Create(const char* pName, size_t nNumElements, size_t stElementSize, eBufferType eBufferType,
            void* pInitialData) override;
        bool SetRaw(void* pData, size_t nNumElements, size_t stElementSize, eBufferType eBufferType) override;
        uint8* Map(eBufferAccess nBufferAccess) override;
        bool Unmap() override;

        vk::Buffer m_Buffer = nullptr;
        VulkanPoolAllocator* m_pOriginalAllocator = nullptr;
        void* m_pBaseAddress = nullptr; // May or may not be CPU visible, that's why we used ScopedMapping

        VulkanGpuBuffer* m_pStagingBuffer = nullptr; // CPU visible storage for the mapped data when staging is needed

        eQueueType m_nCurrentQueueType = eQueueType::kNone;
        vk::PipelineStageFlags2 m_nCurrentStage = vk::PipelineStageFlagBits2::eNone;
        vk::AccessFlags2 m_nCurrentAccess = vk::AccessFlagBits2::eNone;
    };
}
