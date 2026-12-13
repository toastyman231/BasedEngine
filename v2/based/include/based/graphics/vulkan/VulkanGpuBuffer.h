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

        const vk::Buffer& GetBuffer() const { return m_Buffer; }

    private:
        VulkanGpuBuffer() = default;
        ~VulkanGpuBuffer() override = default;

    protected:
        bool OnCreate(const char* pName, size_t nNumElements, size_t stElementSize, eBufferType eBufferType,
            void* pInitialData) override;
        void OnDestroy() override;
        bool OnSetRaw(void* pData, size_t nNumElements, size_t stElementSize, eBufferType eBufferType) override;
        uint8* OnMap(eBufferAccess nBufferAccess) override;
        bool OnUnmap() override;

    private:
        void Reset();
        
        vk::Buffer m_Buffer = nullptr;
        VulkanPoolAllocator* m_pOriginalAllocator = nullptr;
        void* m_pBaseAddress = nullptr; // May or may not be CPU visible, that's why we used ScopedMapping
        vk::DeviceAddress m_DeviceAddress = 0;

        VulkanGpuBuffer* m_pStagingBuffer = nullptr; // CPU visible storage for the mapped data when staging is needed
        
        vk::PipelineStageFlags2 m_nCurrentStage = vk::PipelineStageFlagBits2::eNone;
        vk::AccessFlags2 m_nCurrentAccess = vk::AccessFlagBits2::eNone;
        eQueueType m_nCurrentQueueType = eQueueType::kNone;
    };
}
