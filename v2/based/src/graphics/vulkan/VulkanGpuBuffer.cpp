#include "pch.h"
#include "graphics/vulkan/VulkanGpuBuffer.h"

#include "Engine.h"
#include "graphics/GraphicsPlatformDefines.h"
#include "graphics/RenderManager.h"
#include "graphics/vulkan/VulkanGraphicsContext.h"
#include "graphics/vulkan/VulkanPoolAllocator.h"

namespace based
{
    bool VulkanGpuBuffer::OnCreate(const char* pName, size_t nNumElements, size_t stElementSize,
        eBufferType eBufferType, void* pInitialData)
    {
        BASED_ASSERT(g_pCurrentGraphicsPool, "Can't allocate a buffer without a graphics pool set!");
        if (!g_pCurrentGraphicsPool) return false;
        BASED_ASSERT(nNumElements > 0, "Don't create a buffer with 0 elements!");
        if (nNumElements == 0) return false;
        BASED_ASSERT(stElementSize > 0, "Don't create a buffer with no size!");
        if (stElementSize == 0) return false;

        if (m_bCreated)
        {
            Destroy();
        }

        if (pName)
        {
            strncpy(m_strName, pName, kMaxNameLength - 1);
            m_strName[kMaxNameLength - 1] = '\0';
        }

        m_nNumElements = nNumElements;
        m_stElementSize = stElementSize;
        m_bCreated = true;

        size_t stAlignment = GetAlignment(eBufferType);
        
        m_Buffer = VulkanPoolAllocator::AllocateBuffer(nNumElements * stElementSize, stAlignment,
            &m_pBaseAddress, m_DeviceAddress);
        BASED_ASSERT(m_pBaseAddress, "Could not allocate graphics memory!");
        BASED_ASSERT(m_DeviceAddress, "Could not get device address for buffer!");
        if (!m_pBaseAddress || !m_DeviceAddress) return false;

        m_pOriginalAllocator = dynamic_cast<VulkanPoolAllocator*>(GetAllocator(*g_pCurrentGraphicsPool));
        BASED_ASSERT_FMT(m_pOriginalAllocator, "Could not get allocator for pool {}!", g_pCurrentGraphicsPool->GetPoolID());

        if (pInitialData)
        {
            void* pStagingAddress = OnMap(eBufferAccess::kWrite);

            memcpy(pStagingAddress, pInitialData, nNumElements * stElementSize);

            OnUnmap();
        }

        return true;
    }

    void VulkanGpuBuffer::OnDestroy()
    {
        // TODO: Deferred destroy queue (it only needs the pointer and what pool to dealloc from, so we can clear this object out safely)
        //MemoryManager::GraphicsMemFree(m_pBaseAddress);

        Reset();
    }
    
    bool VulkanGpuBuffer::OnSetRaw(void* pData, size_t nNumElements, size_t stElementSize, eBufferType eBufferType)
    {
        BASED_ASSERT(m_pOriginalAllocator, "The allocator that was used to allocate this buffer is needed!");
        if (!m_pOriginalAllocator) return false;
        BASED_ASSERT(nNumElements > 0, "Don't create a buffer with 0 elements!");
        if (nNumElements == 0) return false;
        BASED_ASSERT(stElementSize > 0, "Don't create a buffer with no size!");
        if (stElementSize == 0) return false;

        void* pStagingAddress = OnMap(eBufferAccess::kWrite);

        memcpy(pStagingAddress, pData, nNumElements * stElementSize);

        OnUnmap();

        return true;
    }
    
    uint8* VulkanGpuBuffer::OnMap(eBufferAccess nBufferAccess)
    {
        BASED_ASSERT(!m_bIsMapped, "Do not map an already mapped buffer! Unmap it first, then call this.");
        if (m_bIsMapped) return nullptr;

        m_eLastBufferAccess = nBufferAccess;
        m_bIsMapped = true;

        // Enable this to debug the staging buffer pipeline
#ifndef BASED_ALWAYS_USE_STAGING
        if (m_pOriginalAllocator && m_pOriginalAllocator->IsHostMapped())
        {
            return static_cast<uint8*>(m_pBaseAddress);
        }
#endif

        AllocatorScope ac(g_pCurrentMemoryPool, ePoolIdentifier::kStagingPool);

        m_pStagingBuffer = new VulkanGpuBuffer();
        const bool bResult = m_pStagingBuffer->OnCreate("StagingBuffer", m_nNumElements, m_stElementSize,
            m_eBufferType, nullptr);
        BASED_ASSERT(bResult, "Could not Create staging buffer!");
        if (!bResult)
        {
            Reset();
            return nullptr;
        }

        if (nBufferAccess == eBufferAccess::kRead || nBufferAccess == eBufferAccess::kReadWrite)
        {
            PlatformGraphicsContext& GC = GetVulkanContext(Engine::Instance().GetRenderManager().GetGraphicsContext());

            GC.CopyBuffer(m_pStagingBuffer, this);
        }

        return static_cast<uint8*>(m_pStagingBuffer->m_pBaseAddress);
    }
    
    bool VulkanGpuBuffer::OnUnmap()
    {
        BASED_ASSERT(m_bIsMapped, "Do not unmap a buffer that hasn't been mapped!");
        if (!m_bIsMapped) return false;
        
        m_bIsMapped = false;

#ifndef BASED_ALWAYS_USE_STAGING
        if (m_pOriginalAllocator && m_pOriginalAllocator->IsHostMapped())
        {
            return false;
        }
#endif
        
        // When writing to GPU, unmap should issue a split, even for ScopedMappings

        if (m_eLastBufferAccess == eBufferAccess::kWrite || m_eLastBufferAccess == eBufferAccess::kReadWrite)
        {
            PlatformGraphicsContext& GC = GetVulkanContext(Engine::Instance().GetRenderManager().GetGraphicsContext());

            GC.CopyBuffer(this, m_pStagingBuffer);
        }

        AllocatorScope ac(g_pCurrentMemoryPool, ePoolIdentifier::kStagingPool);

        // The buffer will stick around long enough to be copied before being destroyed
        m_pStagingBuffer->Destroy();
        m_pStagingBuffer = nullptr;

        return true;
    }

    void VulkanGpuBuffer::Reset()
    {
        m_Buffer = nullptr;
        m_pOriginalAllocator = nullptr;
        m_pBaseAddress = nullptr;

        m_pStagingBuffer = nullptr;

        m_nCurrentQueueType = eQueueType::kNone;
        m_nCurrentStage = vk::PipelineStageFlagBits2::eNone;
        m_nCurrentAccess = vk::AccessFlagBits2::eNone;

        m_bIsMapped = false;
        m_eLastBufferAccess = eBufferAccess::kRead;
    }

    size_t VulkanGpuBuffer::GetAlignment(eBufferType nBufferType)
    {
        switch (nBufferType) {
        case eBufferType::kUniform:
            return kVulkanMaxBufferAlignment;
        case eBufferType::kStorage:
        case eBufferType::kVertexIndex:
            return kVulkanDefaultBufferAlignment;
        }

        // Unreachable
        return kVulkanDefaultBufferAlignment;
    }
}
