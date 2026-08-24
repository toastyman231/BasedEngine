#include "pch.h"
#include "graphics/vulkan/VulkanGpuBuffer.h"

#include "graphics/vulkan/VulkanPoolAllocator.h"
#include "memory/MemoryManager.h"

namespace based
{
    bool VulkanGpuBuffer::Create(const char* pName, size_t nNumElements, size_t stElementSize, eBufferType eBufferType,
        void* pInitialData)
    {
        BASED_ASSERT(g_pCurrentGraphicsPool, "Can't allocate a buffer without a graphics pool set!");
        if (!g_pCurrentGraphicsPool) return false;

        size_t stAlignment;
        switch (m_eBufferType) {
        case eBufferType::kUniform:
            stAlignment = kVulkanMaxBufferAlignment;
            break;
        case eBufferType::kStorage:
            stAlignment = kVulkanDefaultBufferAlignment;
            break;
        case eBufferType::kVertexIndex:
            stAlignment = kVulkanDefaultBufferAlignment;
            break;
        }
        
        m_pBaseAddress = MemoryManager::GraphicsMemAlign(nNumElements * stElementSize, stAlignment);
        BASED_ASSERT(m_pBaseAddress, "Could not allocate graphics memory!");
        if (!m_pBaseAddress) return false;

        m_pOriginalAllocator = dynamic_cast<VulkanPoolAllocator*>(GetAllocator(*g_pCurrentGraphicsPool));
        BASED_ASSERT_FMT(m_pOriginalAllocator, "Could not get allocator for pool {}!", g_pCurrentGraphicsPool->GetPoolID());

        if (pInitialData)
        {
            if (m_pOriginalAllocator->IsHostMapped())
            {
                memcpy(m_pBaseAddress, pInitialData, nNumElements * stElementSize);
            } else
            {
                // TODO: Copy down to staging buffer, then map pointer
            }
        }

        return true;
    }

    bool VulkanGpuBuffer::SetRaw(void* pData, size_t nNumElements, size_t stElementSize, eBufferType eBufferType)
    {
        BASED_ASSERT(m_pOriginalAllocator, "The allocator that was used to allocate this buffer is needed!");
        if (!m_pOriginalAllocator) return false;

        if (m_pOriginalAllocator->IsHostMapped())
        {
            memcpy(m_pBaseAddress, pData, nNumElements * stElementSize);
        } else
        {
            // TODO: Copy down to staging buffer, then map pointer
        }

        return true;
    }

    void VulkanGpuBuffer::Destroy()
    {
        m_pOriginalAllocator = nullptr;
        m_pBaseAddress = nullptr;
    }
    
    IGpuBuffer::ScopedMapping VulkanGpuBuffer::GetMapping() const
    {
        BASED_ASSERT(m_pBaseAddress, "Need a base address to map!");
        BASED_ASSERT(m_pOriginalAllocator, "Need the original allocator that made this buffer!");

        if (m_pOriginalAllocator->IsHostMapped())
        {
            return MakeScopedMapping(m_pBaseAddress, m_nNumElements, m_stElementSize);
        }

        auto maybeHeader = m_pOriginalAllocator->FindHeader(m_pBaseAddress);
        BASED_ASSERT_FMT(maybeHeader.has_value(), "Could not find header for allocation {}!", m_pBaseAddress);
    
        auto* pHeader = maybeHeader.value();
        
    }
}
