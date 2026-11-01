#pragma once
#include <vma/vk_mem_alloc.h>
#include <vulkan/vulkan.hpp>

#include "BasedDefines.h"
#include "memory/MemoryPoolAllocator.h"
#include "memory/MemoryPoolHeader.h"

static constexpr size_t kVulkanMaxImageAlignment = 4 * 1024 * 1024;
static constexpr size_t kVulkanMaxBufferAlignment = 256;
static constexpr size_t kVulkanDefaultBufferAlignment = 16;

namespace based
{
    class VulkanPoolAllocator final : public IMemoryPoolAllocator, public MemoryPoolPrivateAccess
    {
    public:
        enum class eVulkanPoolUsage : uint8
        {
            kNone,
            kUseLinearAlgorithm = 1 << 0,
            kAllBufferUsage     = 1 << 1
        };

        struct Header final
        {
            VmaVirtualAllocation m_Alloc;
            size_t m_Size;
            IMemoryPoolAllocator* m_pAllocator;

            Header(VmaVirtualAllocation alloc, size_t size, IMemoryPoolAllocator* pAllocator)
                : m_Alloc(alloc)
                , m_Size(size)
                , m_pAllocator(pAllocator)
            {}
        };
        
        // nMemoryTypeIndex should be one of the values defined below
        bool Initialize(const PoolDescriptor& poolDescriptor, uint32 nMemoryTypeIndex, eVulkanPoolUsage flags);
        void Shutdown();
        
        [[nodiscard]] void* Allocate(size_t bytes) override;
        [[nodiscard]] void* Allocate(size_t size, size_t alignment) override;
        [[nodiscard]] void* Reallocate(void* ptr, size_t size) override;
        void Deallocate(void* ptr) override;
        [[nodiscard]] bool IsPointerFromAllocator(void* ptr) const override;
        PoolStats GetPoolStats(MemoryPoolHeader* pHeader) override;

        [[nodiscard]] static vk::Buffer AllocateBuffer(size_t bytes, size_t alignment, void** pOutPtr, vk::DeviceAddress& outDeviceAddress);

        static uint32 FindMemoryTypeIndex(vk::MemoryPropertyFlags required, 
            vk::MemoryPropertyFlags preferred = static_cast<vk::MemoryPropertyFlags>(0));
        [[nodiscard]] std::optional<const Header*> FindHeader(void* ptr) const;

        void GetAllocationInfo(VmaVirtualAllocation pAlloc, VmaVirtualAllocationInfo* pAllocInfo) const;
        
        const vk::DeviceMemory& GetBaseGPUAddress() const { return m_GPUBaseAddress; }
        vk::DeviceSize GetGPUBaseOffset() const { return m_GPUOffset; }
        void* GetBaseCPUAddress() const { return m_pCPUBaseAddress; }
        bool IsHostMapped() const { return m_bHostMapped; }

    private:
        std::unordered_map<void*, Header> m_AllocationMap;
        
        VmaPool m_Pool = nullptr;
        VmaVirtualBlock m_VirtualBlock = nullptr;
        vk::DeviceMemory m_GPUBaseAddress = nullptr;
        vk::DeviceSize m_GPUOffset = 0;
        void* m_pCPUBaseAddress = nullptr;
        VmaAllocation m_BaseAllocation = nullptr;
        eVulkanPoolUsage m_CreationFlags = eVulkanPoolUsage::kNone;
        bool m_bHostMapped = false;
    };

    DEFINE_ENUM_CLASS_BITWISE_OPERATORS(VulkanPoolAllocator::eVulkanPoolUsage)
}
