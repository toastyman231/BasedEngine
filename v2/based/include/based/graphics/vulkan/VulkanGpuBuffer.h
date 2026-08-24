#pragma once
#include "graphics/IGpuBuffer.h"

#include "memory/MemoryPoolHeader.h"

#include <vulkan/vulkan.hpp>

namespace based
{
    class VulkanPoolAllocator;

    class VulkanGpuBuffer final : public IGpuBuffer, public MemoryPoolPrivateAccess
    {
        template <typename T, eBufferType kBufferType>
        friend class GpuBuffer;
    public:

        // Don't call this directly, prefer GpuBuffer::Destroy
        void Destroy() override;
        ScopedMapping GetMapping() const override;

    private:
        VulkanGpuBuffer() = default;
        ~VulkanGpuBuffer() override = default;

        bool Create(const char* pName, size_t nNumElements, size_t stElementSize, eBufferType eBufferType,
            void* pInitialData) override;
        bool SetRaw(void* pData, size_t nNumElements, size_t stElementSize, eBufferType eBufferType) override;

        VulkanPoolAllocator* m_pOriginalAllocator = nullptr;
        void* m_pBaseAddress = nullptr; // May or may not be CPU visible, that's why we used ScopedMapping
    };
}
