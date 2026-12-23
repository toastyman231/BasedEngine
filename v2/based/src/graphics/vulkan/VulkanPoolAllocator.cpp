#include "pch.h"
#include "graphics/vulkan/VulkanPoolAllocator.h"

#include <vma/vk_mem_alloc.h>

#include <algorithm>

#include "Engine.h"
#include "graphics/Helpers.h"
#include "graphics/vulkan/VulkanGraphicsEngine.h"
#include "memory/PlatformMemUtils.h"

namespace based
{
    uint32 VulkanPoolAllocator::FindMemoryTypeIndex(vk::MemoryPropertyFlags required, vk::MemoryPropertyFlags preferred)
    {
        VulkanGraphicsEngine& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());
        
        VmaAllocationCreateInfo ci{};
        ci.requiredFlags = static_cast<VkMemoryPropertyFlags>(required);
        ci.preferredFlags = static_cast<VkMemoryPropertyFlags>(preferred);
        uint32 index;
        if (vmaFindMemoryTypeIndex(GE.m_Allocator, ~0u, &ci, &index) == VK_SUCCESS)
        {
            return index;
        } else
        {
            return kInvalidMemoryTypeIndex;
        }
    }

    std::optional<const VulkanPoolAllocator::Header*> VulkanPoolAllocator::FindHeader(void* ptr) const
    {
        auto it = m_AllocationMap.find(ptr);
        if (it == m_AllocationMap.end())
        {
            BASED_ERROR("Could not find header for ptr {}!", ptr);
            return std::nullopt;
        }

        return &it->second;
    }

    void VulkanPoolAllocator::GetAllocationInfo(VmaVirtualAllocation pAlloc, VmaVirtualAllocationInfo* pAllocInfo) const
    {
        vmaGetVirtualAllocationInfo(m_VirtualBlock, pAlloc, pAllocInfo);
    }

    bool VulkanPoolAllocator::Initialize(const PoolDescriptor& poolDescriptor, uint32 nMemoryTypeIndex, eVulkanPoolUsage flags)
    {
        AllocatorScope ac(ePoolIdentifier::kPersistentPool);
        
        VulkanGraphicsEngine& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());
        m_CreationFlags = flags;

        VmaPoolCreateInfo poolCI{
            .memoryTypeIndex = nMemoryTypeIndex,
            .blockSize = poolDescriptor.m_stPoolSize,
            .minBlockCount = 1,
            .maxBlockCount = 1
        };

        if (vmaCreatePool(GE.m_Allocator, &poolCI, &m_Pool) != VK_SUCCESS) return false;

        VkMemoryRequirements reqs;
        reqs.size = poolDescriptor.m_stPoolSize,
        reqs.alignment = HasBit(flags, eVulkanPoolUsage::kAllBufferUsage)
                    ? kVulkanMaxBufferAlignment
                    : kVulkanMaxImageAlignment;
        reqs.memoryTypeBits = 1u << nMemoryTypeIndex;
        VmaAllocationCreateInfo allocCI{};
        allocCI.pool = m_Pool;
        allocCI.flags = 0;
        // Even if CPU visibility is preferred, but couldn't be acquired, this flag will just fail, which is okay
        // since a CPU-visibility-preferred pool doesn't require it anyway
        if (HasBit(poolDescriptor.m_eGPUMemRequirements, eGPUMemoryRequirements::kCPUVisibleRequired)
            || HasBit(poolDescriptor.m_eGPUMemRequirements, eGPUMemoryRequirements::kCPUVisiblePreferred))
            allocCI.flags |= VMA_ALLOCATION_CREATE_MAPPED_BIT;
        
        VmaAllocationInfo blockInfo;
        if (vmaAllocateMemory(GE.m_Allocator, &reqs, &allocCI, &m_BaseAllocation, &blockInfo) != VK_SUCCESS) return false;

        m_GPUBaseAddress = blockInfo.deviceMemory;
        m_GPUOffset = blockInfo.offset;
        m_pCPUBaseAddress = blockInfo.pMappedData;
        m_bHostMapped = m_pCPUBaseAddress != nullptr;

        if (!m_pCPUBaseAddress)
        {
            m_pCPUBaseAddress = AllocateSystemMemory(poolDescriptor.m_stPoolSize, true, false, false);
        }

        // Everything, even textures is actually just an offset into a big pre-allocated buffer
        VmaVirtualBlockCreateInfo virtualBlockCI{
            .size = poolDescriptor.m_stPoolSize
        };
        virtualBlockCI.flags = HasBit(flags, eVulkanPoolUsage::kUseLinearAlgorithm)
                                    ? VMA_POOL_CREATE_LINEAR_ALGORITHM_BIT
                                    : 0;
        if (vmaCreateVirtualBlock(&virtualBlockCI, &m_VirtualBlock) != VK_SUCCESS) return false;

        return true;
    }
    
    void VulkanPoolAllocator::Shutdown()
    {
        AllocatorScope ac(ePoolIdentifier::kPersistentPool);
        
        VulkanGraphicsEngine& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());
        
        // Because all of our pools are actually megabuffers, we can just free the base address before destroying the pool
        vmaFreeMemory(GE.m_Allocator, m_BaseAllocation);
        vmaDestroyPool(GE.m_Allocator, m_Pool);
    }
    
    void* VulkanPoolAllocator::Allocate(size_t bytes)
    {
        BASED_ASSERT(!HasBit(m_CreationFlags, eVulkanPoolUsage::kAllBufferUsage),
            "You must specify an alignment if you're allocating something other than a buffer!");

        return Allocate(bytes, kVulkanDefaultBufferAlignment);
    }
    
    void* VulkanPoolAllocator::Allocate(size_t size, size_t alignment)
    {
        AllocatorScope ac(ePoolIdentifier::kPersistentPool);
        
        VmaVirtualAllocationCreateInfo allocCI{
            .size = size,
            .alignment = alignment
        };
        VmaVirtualAllocation vAlloc;
        vk::DeviceSize offset;
        check(vmaVirtualAllocate(m_VirtualBlock, &allocCI, &vAlloc, &offset));

        void* result = static_cast<char*>(m_pCPUBaseAddress) + offset;
        auto [it, bSuccess] = m_AllocationMap.try_emplace(result, vAlloc, size, this);
        BASED_ASSERT_FMT(bSuccess, "Error putting allocation at offset {} into header map!", std::to_string(offset));

        return result;
    }
    
    void* VulkanPoolAllocator::Reallocate(void* ptr, size_t size)
    {
        BASED_ASSERT(false, "Don't reallocate GPU objects!");
        return nullptr;
    }
    
    void VulkanPoolAllocator::Deallocate(void* ptr)
    {
        AllocatorScope ac(ePoolIdentifier::kPersistentPool);
        
        auto maybeHeader = FindHeader(ptr);
        BASED_ASSERT_FMT(maybeHeader.has_value(), "Header could not be found for pointer {}!", ptr);
        if (!maybeHeader.has_value()) return;

        const Header* pHeader = maybeHeader.value();
        vmaVirtualFree(m_VirtualBlock, pHeader->m_Alloc);
        m_AllocationMap.erase(ptr);
    }
    
    bool VulkanPoolAllocator::IsPointerFromAllocator(void* ptr) const
    {
        return m_AllocationMap.contains(ptr);
    }
    
    PoolStats VulkanPoolAllocator::GetPoolStats(MemoryPoolHeader* pHeader)
    {
        AllocatorScope ac(ePoolIdentifier::kPersistentPool);

        VmaDetailedStatistics stats;
        vmaCalculateVirtualBlockStatistics(m_VirtualBlock, &stats);

        static PoolStats poolStats;

        poolStats.stTotalSize        = stats.statistics.blockBytes;
        poolStats.stUsedBytes        = stats.statistics.allocationBytes;

        size_t totalUnusedBytes      = poolStats.stTotalSize - poolStats.stUsedBytes;
        poolStats.stFreeBytes        = totalUnusedBytes; 

        // For VMA this is actually bytes lost to alignment gaps
        poolStats.stOverheadBytes    = totalUnusedBytes - static_cast<size_t>(stats.unusedRangeSizeMax);

        poolStats.stPeakUsed         = std::max(poolStats.stPeakUsed, poolStats.stUsedBytes);

        poolStats.stAllocationCount  = static_cast<size_t>(stats.statistics.allocationCount);
        poolStats.stFreeBlockCount   = static_cast<size_t>(stats.unusedRangeCount);

        if (poolStats.stFreeBlockCount > 0)
        {
            poolStats.stLargestFreeBlock  = stats.unusedRangeSizeMax;
            poolStats.stSmallestFreeBlock = stats.unusedRangeSizeMin;
            poolStats.stAverageFreeBlock  = poolStats.stFreeBytes / poolStats.stFreeBlockCount;
        }
        else
        {
            poolStats.stLargestFreeBlock  = 0;
            poolStats.stSmallestFreeBlock = 0;
            poolStats.stAverageFreeBlock  = 0;
        }

        return poolStats;
    }

    vk::Buffer VulkanPoolAllocator::AllocateBuffer(size_t bytes, size_t alignment, void** pOutPtr, vk::DeviceAddress& outDeviceAddress)
    {
        BASED_ASSERT(pOutPtr != nullptr, "Do not pass a nullptr!");
        if (!pOutPtr) return nullptr;
        
        *pOutPtr = nullptr;
        outDeviceAddress = 0;
        
        void* ptr = MemoryManager::GraphicsMemAlign(bytes, alignment);
        if (!ptr)
        {
            BASED_ERROR("Error allocating buffer!");
            return nullptr;
        }
        
        vk::BufferUsageFlags allUsages =
                  vk::BufferUsageFlagBits::eVertexBuffer
                | vk::BufferUsageFlagBits::eIndexBuffer
                | vk::BufferUsageFlagBits::eUniformBuffer
                | vk::BufferUsageFlagBits::eStorageBuffer
                | vk::BufferUsageFlagBits::eIndirectBuffer
                | vk::BufferUsageFlagBits::eTransferSrc
                | vk::BufferUsageFlagBits::eTransferDst
                | vk::BufferUsageFlagBits::eUniformTexelBuffer
                | vk::BufferUsageFlagBits::eStorageTexelBuffer
                | vk::BufferUsageFlagBits::eShaderDeviceAddress;

        vk::BufferCreateInfo bufferCI{};
        bufferCI.size = bytes;
        bufferCI.usage = allUsages;
        bufferCI.sharingMode = vk::SharingMode::eExclusive;

        VulkanGraphicsEngine& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());

        vk::Buffer result;
        if (GE.GetDevice().createBuffer(&bufferCI,
            VulkanGraphicsEngine::GetAllocationCallbacks(), &result) != vk::Result::eSuccess)
        {
            BASED_ERROR("Error creating buffer!");
            MemoryManager::GraphicsMemFree(ptr);
            return nullptr;
        }

        // If we got to this point the allocation succeeded, so the allocator is almost certainly still valid.
        // Soooooo.... I'm just gonna skip validating this pointer
        VulkanPoolAllocator* pAlloc = dynamic_cast<VulkanPoolAllocator*>(GetAllocator(*g_pCurrentGraphicsPool));

        std::optional<const Header*> maybeHeader = pAlloc->FindHeader(ptr);
        if (!maybeHeader.has_value())
        {
            BASED_ERROR("Could not find header for {}, but buffer allocation and creation went fine. We shouldn't be here?", ptr);
            GE.GetDevice().destroyBuffer(result, VulkanGraphicsEngine::GetAllocationCallbacks());
            MemoryManager::GraphicsMemFree(ptr);
            return nullptr;
        }
        
        const Header* pHeader = maybeHeader.value();
        VmaVirtualAllocationInfo info{};
        pAlloc->GetAllocationInfo(pHeader->m_Alloc, &info);

        GE.GetDevice().bindBufferMemory(result, pAlloc->GetBaseGPUAddress(), info.offset);
        *pOutPtr = ptr;

        vk::BufferDeviceAddressInfo bufferBDAInfo{};
        bufferBDAInfo.setBuffer(result);
        outDeviceAddress = GE.GetDevice().getBufferAddress(&bufferBDAInfo);

        return result;
    }
}
