#include "pch.h"
#include "graphics/vulkan/VulkanGraphicsEngine.h"

#include "core/FileSystem.h"
#include "graphics/Shader.h"
#include "graphics/ShaderReflection.h"
#include "graphics/vulkan/VulkanEnumMappings.h"
#include "graphics/vulkan/VulkanPoolAllocator.h"
#include "graphics/vulkan/VulkanShader.h"
#include "graphics/vulkan/VulkanSystemTexture.h"
#include "memory/PlatformMemUtils.h"

VULKAN_HPP_DEFAULT_DISPATCH_LOADER_DYNAMIC_STORAGE

#define VMA_IMPLEMENTATION
#if defined(__GNUC__) || defined(__clang__)
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wnullability-completeness"
#endif
#include <vma/vk_mem_alloc.h>
#if defined(__GNUC__) || defined(__clang__)
    #pragma GCC diagnostic pop
#endif

#include "Engine.h"
#include "core/App.h"
#include "graphics/Helpers.h"
#include "memory/MemoryManager.h"
#include "memory/MemoryPoolHeader.h"

#if defined(BASED_CONFIG_DEBUG) && !defined(BASED_CONFIG_DEVELOPMENT)
#define BASED_USE_VULKAN_VALIDATION_LAYERS
#endif

namespace based
{

    static void* VkAllocate(void* pUserData, size_t size, size_t alignment, vk::SystemAllocationScope allocScope)
    {
        // TODO: It might be better to set the active pool based on allocScope, but for now I won't bother
        return MemoryManager::MemAlign(size, alignment);
    }

    static void* VkReallocate(void* pUserData, void* pOriginal, size_t size, size_t alignment,
        vk::SystemAllocationScope allocScope)
    {
        return MemoryManager::MemRealloc(pOriginal, size);
    }

    static void  VkFree(void* pUserData, void* pMemory)
    {
        MemoryManager::MemFree(pMemory);
    }

    static void VkInternalAllocNotification(void* pUserData, size_t size, vk::InternalAllocationType allocType,
        vk::SystemAllocationScope allocScope)
    {
        BASED_WARN("Vulkan is internally allocating {} of type {} and scope {}", MemSize{size}, vk::to_string(allocType),
            vk::to_string(allocScope));
    }

    static void VkInternalFreeNotification(void* pUserData, size_t size, vk::InternalAllocationType allocType,
        vk::SystemAllocationScope allocScope)
    {
        BASED_WARN("Vulkan is internally freeing {} of type {} and scope {}", MemSize{size}, vk::to_string(allocType),
            vk::to_string(allocScope));
    }

    static VKAPI_ATTR vk::Bool32 VkDebugCallback(
        vk::DebugUtilsMessageSeverityFlagBitsEXT eMessageSeverity,
        vk::DebugUtilsMessageTypeFlagsEXT eMessageType,
        const vk::DebugUtilsMessengerCallbackDataEXT* pCallbackData,
        void* pUserData)
    {
        static constexpr std::string_view kSuppressedIds[] = {
            "UNASSIGNED-vkAllocateMemory-maxMemoryAllocationSize"
        };

        if (pCallbackData->pMessageIdName)
        {
            for (auto id : kSuppressedIds)
            {
                if (id == pCallbackData->pMessageIdName)
                    return vk::False;
            }
            BASED_DEBUG("Message ID: {}", pCallbackData->pMessageIdName);
        }
        
        switch (eMessageSeverity)
        {
        case vk::DebugUtilsMessageSeverityFlagBitsEXT::eVerbose:
            BASED_DEBUG(pCallbackData->pMessage);
            break;
        case vk::DebugUtilsMessageSeverityFlagBitsEXT::eInfo:
            BASED_INFO(pCallbackData->pMessage);
            break;
        case vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning:
            BASED_WARN(pCallbackData->pMessage);
            break;
        case vk::DebugUtilsMessageSeverityFlagBitsEXT::eError:
            BASED_ERROR(pCallbackData->pMessage);
            break;
        }

        return vk::False;
    }

#ifdef BASED_USE_VULKAN_VALIDATION_LAYERS
    static const std::vector<const char*> vValidationLayers = {
        "VK_LAYER_KHRONOS_validation"
    };
    
    static bool CheckValidationLayers()
    {
        uint32 nLayerCount;
        check(vk::enumerateInstanceLayerProperties(&nLayerCount, nullptr));

        std::vector<vk::LayerProperties> vAvailableLayers(nLayerCount);
        check(vk::enumerateInstanceLayerProperties(&nLayerCount, vAvailableLayers.data()));

        for (const char* pLayerName : vValidationLayers)
        {
            bool bLayerFound = false;

            for (const auto& layerProperties : vAvailableLayers)
            {
                if (strcmp(pLayerName, layerProperties.layerName) == 0)
                {
                    bLayerFound = true;
                    break;
                }
            }

            if (!bLayerFound)
            {
                BASED_ERROR("Could not find validation layer {}!", pLayerName);
                return false;
            }
        }

        return true;
    }
#endif

    // Get the pools sorted by how flexible it is to fall back to other memory types
    // I.e. least flexible (least number of fallback options) allocate first so they take their best fit before
    // some other pool that might be more flexible takes it
    static std::vector<const PoolDescriptor*> GetSortedPoolList(
        std::unordered_map<const PoolDescriptor*, std::vector<uint32>>& poolMemoryTypeMap)
    {
        auto keys = std::views::keys(poolMemoryTypeMap);
        std::vector<const PoolDescriptor*> vOutList(keys.begin(), keys.end());

        std::ranges::sort(vOutList, std::ranges::less{},
            [poolMemoryTypeMap](const PoolDescriptor* a)
            {
               return poolMemoryTypeMap.at(a).size();
            });

        return vOutList;
    }

    static VmaAllocator s_pAllocatorTemp = nullptr; // We store the allocator here so that the Graphics Engine can grab it later
    void SetupGraphicsPools()
    {
        auto& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());
        auto pInstance = static_cast<VkInstance>(GE.GetGlobalInstance());
        auto& device = GE.GetDevice();

        BASED_ASSERT(pInstance, "Invalid Vulkan instance! Did you initialize the graphics engine?");
        BASED_ASSERT(device, "Invalid Vulkan device! Did you initialize the graphics engine?");

#ifdef BASED_CONFIG_DEBUG
        VulkanGraphicsEngine::LogAllHeaps();
#endif
        
        const EngineMemoryPoolDescriptorList& poolList = GetMemoryPoolDescriptors();
        std::unordered_map<const PoolDescriptor*, std::vector<uint32>> poolMemoryTypeMap;
        const bool bSuccess = ValidateGraphicsMemoryPoolSettings(poolList, poolMemoryTypeMap);
        // This assert is skippable, since the pools will attempt to fall back to less-than-ideal configs.
        // It's just to alert you that you might need to reconfigure your pools, or close some other apps.
        BASED_ASSERT(bSuccess, "Invalid graphics pool settings!");

        const std::vector<const PoolDescriptor*> vSortedPoolList = GetSortedPoolList(poolMemoryTypeMap);

        for (const auto pPoolDescriptor : vSortedPoolList)
        {
            BASED_ASSERT(pPoolDescriptor, "Invalid pool descriptor!");
            if (!pPoolDescriptor) continue;
            
            const PoolDescriptor& poolDescriptor = *pPoolDescriptor;
            
            // Skip the invalid and root pool identifiers, and CPU pools
            if (poolDescriptor.m_ePoolID == to_underlying(ePoolIdentifier::kInvalid)
                || poolDescriptor.m_ePoolID == to_underlying(ePoolIdentifier::kRootPool)
                || poolDescriptor.m_stPoolSize == 0
                || !poolDescriptor.m_bIsGPUPool) continue;

            AllocatorScope ac(ePoolIdentifier::kPersistentPool);
            
            BASED_ASSERT_FMT(poolMemoryTypeMap.contains(&poolDescriptor),
                "No valid memory types found for pool {}!", poolDescriptor.m_strPoolName);
            if (!poolMemoryTypeMap.contains(&poolDescriptor)) continue;
            std::vector<uint32>& vValidMemoryTypes = poolMemoryTypeMap[&poolDescriptor];

            VulkanPoolAllocator* pAllocator = new VulkanPoolAllocator();
            VulkanPoolAllocator::eVulkanPoolUsage nFlags = VulkanPoolAllocator::eVulkanPoolUsage::kNone;
            if (HasBit(poolDescriptor.m_ePoolUsageIntent, ePoolUsageIntent::kScratch))
                nFlags |= VulkanPoolAllocator::eVulkanPoolUsage::kUseLinearAlgorithm;
            if (HasBit(poolDescriptor.m_ePoolUsageIntent, ePoolUsageIntent::kBuffers))
                nFlags |= VulkanPoolAllocator::eVulkanPoolUsage::kAllBufferUsage;

            bool bAnySuccess = false;

            for (uint32 nMemoryTypeIndex : vValidMemoryTypes)
            {
                if (pAllocator->Initialize(poolDescriptor, nMemoryTypeIndex, nFlags))
                {
                    MemoryPoolHeader::CreatePool(poolDescriptor.m_strPoolName,
                        static_cast<ePoolIdentifier>(poolDescriptor.m_ePoolID),
                        poolDescriptor.m_stPoolSize, pAllocator,
                        pAllocator->GetBaseCPUAddress());
                    bAnySuccess = true;
                    break;
                } else
                {
                    BASED_WARN(
                        "Error initializing pool {} with memory type index {}!\n"
                        "                          Heap has: {} / {}, need {}.\n"
                        "                          Attempting to fall back...",
                        poolDescriptor.m_strPoolName, nMemoryTypeIndex,
                        MemSize{GE.GetCurrentHeapSizeForMemoryType(nMemoryTypeIndex)},
                        MemSize{GE.GetMaxHeapSizeForMemoryType(nMemoryTypeIndex)},
                        MemSize{poolDescriptor.m_stPoolSize});
                }
            }

            if (!bAnySuccess)
            {
                VulkanGraphicsEngine::LogAllHeaps();
            }
            BASED_ASSERT_FMT(bAnySuccess, "Could not find any valid memory type index to fall back to!");
        }

        BASED_INFO("Finished setting up graphics memory pools!");
    }
    
    size_t GetTotalGraphicsMemoryBytes()
    {
        vk::PhysicalDeviceMemoryBudgetPropertiesEXT budgetProperties{};

        vk::PhysicalDeviceMemoryProperties2 memProperties2{};
        memProperties2.pNext = &budgetProperties;
        
        auto& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());
        GE.GetPhysicalDevice().getMemoryProperties2(&memProperties2);

        vk::DeviceSize nTotalMemory = 0;
        for (uint32_t i = 0; i < memProperties2.memoryProperties.memoryHeapCount; ++i) 
        {
            if (memProperties2.memoryProperties.memoryHeaps[i].flags & vk::MemoryHeapFlagBits::eDeviceLocal) 
            {
                nTotalMemory += memProperties2.memoryProperties.memoryHeaps[i].size;
            }
        }

        return nTotalMemory;
    }
    
    size_t GetAvailableGraphicsMemoryBytes()
    {
        vk::PhysicalDeviceMemoryBudgetPropertiesEXT budgetProperties{};

        vk::PhysicalDeviceMemoryProperties2 memProperties2{};
        memProperties2.pNext = &budgetProperties;
        
        auto& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());
        GE.GetPhysicalDevice().getMemoryProperties2(&memProperties2);

        vk::DeviceSize nAvailableMemory = 0;
        for (uint32_t i = 0; i < memProperties2.memoryProperties.memoryHeapCount; ++i) 
        {
            if (memProperties2.memoryProperties.memoryHeaps[i].flags & vk::MemoryHeapFlagBits::eDeviceLocal) 
            {
                vk::DeviceSize osBudget = budgetProperties.heapBudget[i];
                vk::DeviceSize currentUsage = budgetProperties.heapUsage[i];
                nAvailableMemory += osBudget - currentUsage;
            }
        }
        
        return nAvailableMemory;
    }

    std::vector<uint32> GetAcceptableGPUMemoryTypes(eGPUMemoryRequirements eRequirements)
    {
        constexpr uint32 kMaxAcceptableMemTypes = 3;
        BASED_ASSERT(
            !HasBit(eRequirements, eGPUMemoryRequirements::kCPUVisibleRequired | eGPUMemoryRequirements::kCPUVisiblePreferred), 
                "Memory requirements cannot both require and prefer CPU visibility, pick one!");
        BASED_ASSERT(
            !HasBit(eRequirements, eGPUMemoryRequirements::kDeviceLocalRequired | eGPUMemoryRequirements::kDeviceLocalPreferred),
                "Memory requirements cannot both require and prefer device local, pick one!");
        BASED_ASSERT(
            !HasBit(eRequirements, eGPUMemoryRequirements::kCPUReadbackRequired | eGPUMemoryRequirements::kCPUReadbackPreferred),
                "Memory requirements cannot both require and prefer CPU readback, pick one!");
        
        std::array<vk::MemoryPropertyFlags, kMaxAcceptableMemTypes> vAcceptableMemTypeFlags{};
        std::vector<uint32> vAcceptableMemTypes;
        
        // If we require host visibility, try to get it to be coherent, otherwise fallback to visible only
        // If host visibility is only preferred, then we do the same, except we allow the final fallback slot to not have that requirement
        if (HasBit(eRequirements, eGPUMemoryRequirements::kCPUVisibleRequired))
        {
            BASED_ASSERT(!HasBit(eRequirements, eGPUMemoryRequirements::kNoCPU), "If CPU Visibility is required, you cannot have the NoCPU flag!");
            vAcceptableMemTypeFlags[0] |= vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent;
            vAcceptableMemTypeFlags[1] |= vk::MemoryPropertyFlagBits::eHostVisible;
            vAcceptableMemTypeFlags[2] |= vk::MemoryPropertyFlagBits::eHostVisible;
        } else if (HasBit(eRequirements, eGPUMemoryRequirements::kCPUVisiblePreferred))
        {
            BASED_ASSERT(!HasBit(eRequirements, eGPUMemoryRequirements::kNoCPU), "If CPU Visibility is preferred, you shouldn't have the NoCPU flag!");
            vAcceptableMemTypeFlags[0] |= vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent;
            vAcceptableMemTypeFlags[1] |= vk::MemoryPropertyFlagBits::eHostVisible;
        }
        
        // Mostly the same as above, except there's only one flag we care about here
        if (HasBit(eRequirements, eGPUMemoryRequirements::kDeviceLocalRequired))
        {
            BASED_ASSERT(!HasBit(eRequirements, eGPUMemoryRequirements::kNoGPU), "If Device Local is required, you cannot have the NoGPU flag!");
            vAcceptableMemTypeFlags[0] |= vk::MemoryPropertyFlagBits::eDeviceLocal;
            vAcceptableMemTypeFlags[1] |= vk::MemoryPropertyFlagBits::eDeviceLocal;
            vAcceptableMemTypeFlags[2] |= vk::MemoryPropertyFlagBits::eDeviceLocal;
        } else if (HasBit(eRequirements, eGPUMemoryRequirements::kDeviceLocalPreferred))
        {
            BASED_ASSERT(!HasBit(eRequirements, eGPUMemoryRequirements::kNoGPU), "If Device Local is required, you shouldn't have the NoGPU flag!");
            vAcceptableMemTypeFlags[0] |= vk::MemoryPropertyFlagBits::eDeviceLocal;
            vAcceptableMemTypeFlags[1] |= vk::MemoryPropertyFlagBits::eDeviceLocal;
        }
        
        if (HasBit(eRequirements, eGPUMemoryRequirements::kCPUReadbackRequired))
        {
            BASED_ASSERT(!HasBit(eRequirements, eGPUMemoryRequirements::kNoCPU), "If CPU Visibility is required, you cannot have the NoCPU flag!");
            vAcceptableMemTypeFlags[0] |= vk::MemoryPropertyFlagBits::eHostCached;
            vAcceptableMemTypeFlags[1] |= vk::MemoryPropertyFlagBits::eHostCached;
            vAcceptableMemTypeFlags[2] |= vk::MemoryPropertyFlagBits::eHostCached;
        } else if (HasBit(eRequirements, eGPUMemoryRequirements::kCPUReadbackPreferred))
        {
            BASED_ASSERT(!HasBit(eRequirements, eGPUMemoryRequirements::kNoCPU), "If CPU Visibility is preferred, you shouldn't have the NoCPU flag!");
            vAcceptableMemTypeFlags[0] |= vk::MemoryPropertyFlagBits::eHostCached;
            vAcceptableMemTypeFlags[1] |= vk::MemoryPropertyFlagBits::eHostCached;
        }
        
        for (uint32 i = 0; i < kMaxAcceptableMemTypes; ++i)
        {
            if (vAcceptableMemTypeFlags[i] != static_cast<vk::MemoryPropertyFlags>(0))
            {
                uint32 index = VulkanPoolAllocator::FindMemoryTypeIndex(vAcceptableMemTypeFlags[i]);
                if (index != kInvalidMemoryTypeIndex 
                    && std::ranges::find(vAcceptableMemTypes, index) == vAcceptableMemTypes.end())
                {
                    vAcceptableMemTypes.emplace_back(index);
                }
            }
        }
        
        return vAcceptableMemTypes;
    }

    bool ValidateGraphicsMemoryPoolSettings(const EngineMemoryPoolDescriptorList& poolList, 
        std::unordered_map<const PoolDescriptor*, std::vector<uint32>>& outPoolMemoryTypeMap)
    {
        // Resolve pool memory type map
        for (const auto& poolDescriptor : poolList.pools | std::views::values)
        {
            if (poolDescriptor.m_ePoolID == to_underlying(ePoolIdentifier::kRootPool)
                || !poolDescriptor.m_bIsGPUPool) continue;
            
            BASED_ASSERT(poolDescriptor.m_ePoolID != to_underlying(ePoolIdentifier::kInvalid),
                "Pool descriptor has invalid ID, did you define all the engine pools?");
            if (poolDescriptor.m_ePoolID == to_underlying(ePoolIdentifier::kInvalid)) return false;
            
            outPoolMemoryTypeMap.emplace(&poolDescriptor, GetAcceptableGPUMemoryTypes(poolDescriptor.m_eGPUMemRequirements));
            
            size_t stPoolSize = poolDescriptor.m_stPoolSize;
            const std::string_view strPoolName = poolDescriptor.m_strPoolName;
            BASED_ASSERT_FMT(stPoolSize > 0, "Invalid size {} for pool {}, {}!", stPoolSize, poolDescriptor.m_ePoolID, strPoolName);
            if (stPoolSize <= 0) return false;
        }
        
        // Multiple memory type indices can use the same heap, so we group our pools by the heap they fall into when
        // checking if there's enough memory for our pools
        std::unordered_map<uint32, size_t> sizesByHeapMap;
        auto& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());
        auto device = GE.GetPhysicalDevice();
        
        vk::PhysicalDeviceMemoryProperties memProps;
        device.getMemoryProperties(&memProps);
        
        // Group pools by tier 0 (ideal memory type index) and sum pool totals
        for (const auto& poolDescriptor : poolList.pools | std::views::values)
        {
            if (poolDescriptor.m_ePoolID == to_underlying(ePoolIdentifier::kRootPool)
                || !poolDescriptor.m_bIsGPUPool) continue;
            
            uint32 nIdealMemTypeIndex = outPoolMemoryTypeMap[&poolDescriptor][0];
            uint32 nHeapIndex = memProps.memoryTypes[nIdealMemTypeIndex].heapIndex;
            
            if (sizesByHeapMap.contains(nHeapIndex))
            {
                sizesByHeapMap[nHeapIndex] += poolDescriptor.m_stPoolSize;
            } else
            {
                sizesByHeapMap.emplace(nHeapIndex, poolDescriptor.m_stPoolSize);
            }
        }
        
        // Get device properties again here, in case they've changed
        device.getMemoryProperties(&memProps);
        
        // Ensure heaps have enough memory for the ideal config
        for (const auto& [nHeapIndex, size] : sizesByHeapMap)
        {
            vk::DeviceSize nHeapSize = memProps.memoryHeaps[nHeapIndex].size;
            BASED_ASSERT_FMT(nHeapSize > size, "Not enough memory in heap {}! Want: {}, have: {}",
                nHeapIndex, MemSize{size}, MemSize{nHeapSize});
            if (nHeapSize <= size) return false;
        }

        return true;
    }

    uint64 VulkanGraphicsEngine::Submit(const vk::SubmitInfo& submitInfo, const vk::Fence& fence)
    {
        std::scoped_lock lock(m_GraphicsMutex);
        return SubmitInternal(m_GraphicsQueue, m_GraphicsTimelineSemaphore, submitInfo, fence);
    }

    uint64 VulkanGraphicsEngine::SubmitCompute(const vk::SubmitInfo& submitInfo, const vk::Fence& fence)
    {
        std::scoped_lock lock(m_ComputeMutex);
        return SubmitInternal(m_ComputeQueue, m_ComputeTimelineSemaphore, submitInfo, fence);
    }

    uint64 VulkanGraphicsEngine::SubmitTransfer(const vk::SubmitInfo& submitInfo, const vk::Fence& fence)
    {
        std::scoped_lock lock(m_TransferMutex);
        return SubmitInternal(m_TransferQueue, m_TransferTimelineSemaphore, submitInfo, fence);
    }

    const vk::AllocationCallbacks* VulkanGraphicsEngine::GetAllocationCallbacks()
    {
        static vk::AllocationCallbacks allocCallbacks;
        static bool bDoOnce = false;
        if (!bDoOnce)
        {
            allocCallbacks.setPfnAllocation(VkAllocate)
                        .setPfnReallocation(VkReallocate)
                        .setPfnFree(VkFree)
                        .setPfnInternalAllocation(VkInternalAllocNotification)
                        .setPfnInternalFree(VkInternalFreeNotification);
            bDoOnce = true;
        }

        return &allocCallbacks;
    }

    vk::DeviceSize VulkanGraphicsEngine::GetMaxHeapSizeForMemoryType(uint32 nMemoryTypeIndex)
    {
        auto& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());
        
        vk::PhysicalDeviceMemoryProperties memProperties = GE.GetPhysicalDevice().getMemoryProperties();

        uint32_t heapIndex = memProperties.memoryTypes[nMemoryTypeIndex].heapIndex;

        return memProperties.memoryHeaps[heapIndex].size;
    }

    vk::DeviceSize VulkanGraphicsEngine::GetCurrentHeapSizeForMemoryType(uint32 nMemoryTypeIndex)
    {
        auto& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());
        
        vk::PhysicalDeviceMemoryProperties memProperties = GE.GetPhysicalDevice().getMemoryProperties();

        uint32_t heapIndex = memProperties.memoryTypes[nMemoryTypeIndex].heapIndex;

        std::array<VmaBudget, VK_MAX_MEMORY_HEAPS> budgets{};
        vmaGetHeapBudgets(GE.m_Allocator, budgets.data());

        const VmaBudget& budget = budgets[heapIndex];

        double fBudgetGiB = static_cast<double>(budget.budget) / (1024.0 * 1024.0 * 1024.0);
        double fUsageGiB  = static_cast<double>(budget.usage)  / (1024.0 * 1024.0 * 1024.0);
        double fAvailGiB  = fBudgetGiB - fUsageGiB;

        return fAvailGiB;
    }

    void VulkanGraphicsEngine::LogAllHeaps()
    {
        auto& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());
        
        vk::PhysicalDeviceMemoryProperties memProperties = GE.GetPhysicalDevice().getMemoryProperties();
        
        std::array<VmaBudget, VK_MAX_MEMORY_HEAPS> budgets{};
        vmaGetHeapBudgets(GE.m_Allocator, budgets.data());

        for (uint32_t i = 0; i < memProperties.memoryHeapCount; ++i)
        {
            auto& b = budgets[i];
            BASED_INFO("Heap {} [{}{}]: size={} budget={}, usage={}, blockBytes={}, allocationBytes={}",
                i,
                (memProperties.memoryHeaps[i].flags & vk::MemoryHeapFlagBits::eDeviceLocal) ? "DEVICE_LOCAL" : "",
                "",
                MemSize{memProperties.memoryHeaps[i].size},
                MemSize{b.budget},
                MemSize{b.usage},
                MemSize{b.statistics.blockBytes},
                MemSize{b.statistics.allocationBytes});
        }
    }

    eTextureFormat VulkanGraphicsEngine::GetRenderTargetFormat() const
    {
        // TODO: Consider B10R11G11 for HDR mode
        return m_bHDRMode ? eTextureFormat::kRGBA16_SFLOAT : eTextureFormat::kRGBA8_SRGB;
    }

    eTextureFormat VulkanGraphicsEngine::GetDepthFormat() const
    {
        static eTextureFormat nTextureFormat = eTextureFormat::kNone;
        
        if (nTextureFormat == eTextureFormat::kNone)
        {
            vk::Format nDepthFormat = vk::Format::eUndefined;
            auto& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());

            // Yes, we're iterating the entire format list. This is only done once and then cached, so it's probably fine.
            // The reason is so that I don't have to maintain two lists of formats
            using EnumType = std::underlying_type_t<eTextureFormat>;
            for (size_t i = std::numeric_limits<EnumType>::min();
                i < enchantum::count<eTextureFormat>; ++i)
            {
                vk::FormatProperties2 formatProperties{};
                eTextureFormat nEngineFormat = static_cast<eTextureFormat>(i);
                if (nEngineFormat == eTextureFormat::kNone)
                    continue;
                
                vk::Format nFormat = VulkanTextureFormatMap.map(nEngineFormat);
                
                GE.GetPhysicalDevice().getFormatProperties2(nFormat, &formatProperties);
                if (formatProperties.formatProperties.optimalTilingFeatures
                    & vk::FormatFeatureFlagBits::eDepthStencilAttachment)
                {
                    nDepthFormat = nFormat;
                    break;
                }
            }
            if (nDepthFormat == vk::Format::eUndefined)
            {
                nDepthFormat = vk::Format::eD32Sfloat; // Should be available on all devices
            }
            nTextureFormat = VulkanTextureFormatMap.map(nDepthFormat);
        }

        return nTextureFormat;
    }

    uint32 VulkanGraphicsEngine::GetQueueFamilyIndexForType(eQueueType nType) const
    {
        switch (nType)
        {
        case eQueueType::kNone:
            return vk::QueueFamilyIgnored;
        case eQueueType::kGraphics:
            return GetGraphicsQueueFamilyIndex();
        case eQueueType::kCompute:
            return GetComputeQueueFamilyIndex();
        case eQueueType::kTransfer:
            return GetTransferQueueFamilyIndex();
        }

        BASED_ASSERT(false, "Unreachable!");
        return vk::QueueFamilyIgnored;
    }

    static void SetupVMA()
    {
        auto& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());
        auto pInstance = static_cast<VkInstance>(GE.GetGlobalInstance());
        auto& device = GE.GetDevice();

        BASED_ASSERT(pInstance, "Invalid Vulkan instance! Did you initialize the graphics engine?");
        BASED_ASSERT(device, "Invalid Vulkan device! Did you initialize the graphics engine?");
        
        VmaVulkanFunctions vkFunctions{};
        vkFunctions.vkGetInstanceProcAddr = vkGetInstanceProcAddr;
        vkFunctions.vkGetDeviceProcAddr = vkGetDeviceProcAddr;
        VmaAllocatorCreateInfo allocatorCI{
            .flags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT | VMA_ALLOCATOR_CREATE_EXT_MEMORY_BUDGET_BIT,
            .physicalDevice = GE.GetPhysicalDevice(),
            .device = device,
            .pAllocationCallbacks = *VulkanGraphicsEngine::GetAllocationCallbacks(),
            .pVulkanFunctions = &vkFunctions,
            .instance = pInstance
        };
        check(vmaCreateAllocator(&allocatorCI, &s_pAllocatorTemp));
    }

    void VulkanGraphicsEngine::Initialize()
    {
        AllocatorScope ac(ePoolIdentifier::kPersistentPool);

        VULKAN_HPP_DEFAULT_DISPATCHER.init(vkGetInstanceProcAddr);

        // Get Based app info
        AppInfo basedAppInfo = Engine::Instance().GetApp().GetAppInfo();
        WindowProperties windowProps = Engine::Instance().GetApp().GetWindowProperties();
        const char* pAppName = nullptr;
        if (!basedAppInfo.appName.empty())
        {
            pAppName = basedAppInfo.appName.data();
        } else if (!windowProps.title.empty())
        {
            pAppName = windowProps.title.data();
        } else
        {
            pAppName = "Based App";
        }

        // Instance setup
        vk::ApplicationInfo appInfo;
        appInfo.setPApplicationName(pAppName)
                .setApiVersion(VK_API_VERSION_1_3)
                .setPEngineName("Based Engine");

        std::vector<const char*> vExtensions = PlatformEngine::GetVulkanInstanceExtensions();

#ifdef BASED_USE_VULKAN_VALIDATION_LAYERS
        BASED_ASSERT(CheckValidationLayers(), "Couldn't find all validation layers! Check log for details.");
#endif

        vk::InstanceCreateInfo instanceCI;
        instanceCI.setPApplicationInfo(&appInfo)
#ifdef BASED_USE_VULKAN_VALIDATION_LAYERS
                    .setEnabledLayerCount(static_cast<uint32>(vValidationLayers.size()))
                    .setPpEnabledLayerNames(vValidationLayers.data())
#endif
                    .setEnabledExtensionCount(static_cast<uint32>(vExtensions.size()))
                    .setPpEnabledExtensionNames(vExtensions.data());
        check(vk::createInstance(&instanceCI, GetAllocationCallbacks(), &m_Instance));
        volkLoadInstance(m_Instance);
        VULKAN_HPP_DEFAULT_DISPATCHER.init(m_Instance);

#ifdef BASED_CONFIG_DEBUG
        vk::DebugUtilsMessengerCreateInfoEXT createInfo{};
        createInfo
            .setMessageSeverity(
                vk::DebugUtilsMessageSeverityFlagBitsEXT::eError
                | vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning
                | vk::DebugUtilsMessageSeverityFlagBitsEXT::eVerbose)
            .setMessageType(
                vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral
                | vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation
                | vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance)
            .setPfnUserCallback(VkDebugCallback)
            .setPUserData(nullptr);

        check(m_Instance.createDebugUtilsMessengerEXT(&createInfo, GetAllocationCallbacks(), &m_Messenger));
#endif

        // Physical device setup
        uint32 nDeviceCount = 0;
        check(m_Instance.enumeratePhysicalDevices(&nDeviceCount, nullptr));
        std::vector<vk::PhysicalDevice> vDevices(nDeviceCount);
        check(m_Instance.enumeratePhysicalDevices(&nDeviceCount, vDevices.data()));
        
        uint32 nDeviceIndex = 0;
        for (uint i = 0; i < nDeviceCount; ++i)
        {
            vk::PhysicalDeviceProperties2 deviceProperties{};
            vDevices[i].getProperties2(&deviceProperties);
            if (deviceProperties.properties.deviceType == vk::PhysicalDeviceType::eDiscreteGpu)
            {
                nDeviceIndex = i;
                break;
            }
        }
        m_PhysicalDevice = vDevices[nDeviceIndex];
        
        vk::PhysicalDeviceProperties2 deviceProperties{};
        m_PhysicalDevice.getProperties2(&deviceProperties);
        BASED_INFO("Selected device: {}", deviceProperties.properties.deviceName.data());

        // Queue setup
        uint32 nQueueFamilyCount = 0;
        m_PhysicalDevice.getQueueFamilyProperties(&nQueueFamilyCount, nullptr);
        std::vector<vk::QueueFamilyProperties> vQueueFamProperties(nQueueFamilyCount);
        m_PhysicalDevice.getQueueFamilyProperties(&nQueueFamilyCount, vQueueFamProperties.data());
        
        SetupGraphicsQueueFamily(vQueueFamProperties);

        SetupComputeQueueFamily(vQueueFamProperties);

        SetupTransferQueueFamily(vQueueFamProperties);

        // Queue Family Index -> Number of queues available, Number of queues required
        std::unordered_map<uint32, std::pair<uint32, uint32>> queueFamilyIndexToNumQueues;

        auto addUniqueFamily = [&](uint32 family) {
            if (!queueFamilyIndexToNumQueues.contains(family))
            {
                queueFamilyIndexToNumQueues[family] =
                    {
                        vQueueFamProperties[family].queueCount,
                        1
                    };
            } else
            {
                queueFamilyIndexToNumQueues[family].second++;
            }
        };

        addUniqueFamily(m_nGraphicsQueueFamilyIndex);
        addUniqueFamily(m_nComputeQueueFamilyIndex);
        addUniqueFamily(m_nTransferQueueFamilyIndex);

        m_nNumUniqueQueueFamilies = queueFamilyIndexToNumQueues.size();

        std::vector<vk::DeviceQueueCreateInfo> vDeviceQueueCIs;
        vDeviceQueueCIs.reserve(queueFamilyIndexToNumQueues.size());
        std::array<float, 3> queuePriorities{1.0f, 1.0f, 1.0f};

        for (const auto& [nQueueFamilyIndex, infoPair] : queueFamilyIndexToNumQueues)
        {
            const auto& [nNumQueuesAvailable, nNumQueuesRequested] = infoPair;

            vDeviceQueueCIs.push_back(vk::DeviceQueueCreateInfo{}
                .setQueueFamilyIndex(nQueueFamilyIndex)
                .setQueueCount(std::min(nNumQueuesAvailable, nNumQueuesRequested))
                .setPQueuePriorities(queuePriorities.data()));
        }

        const std::vector<const char*> vDeviceExtensions{ vk::KHRSwapchainExtensionName, vk::EXTMemoryBudgetExtensionName };
        vk::PhysicalDeviceVulkan12Features enabledVk12Features;
        enabledVk12Features.setDescriptorIndexing(true)
                            .setShaderSampledImageArrayNonUniformIndexing(true)
                            .setDescriptorBindingVariableDescriptorCount(true)
                            .setRuntimeDescriptorArray(true)
                            .setBufferDeviceAddress(true)
                            .setTimelineSemaphore(true);
        vk::PhysicalDeviceVulkan13Features enabledVk13Features;
        enabledVk13Features.setPNext(&enabledVk12Features)
                            .setSynchronization2(true)
                            .setDynamicRendering(true);
        vk::PhysicalDeviceFeatures enabledVk10Features;
        enabledVk10Features.setSamplerAnisotropy(VK_TRUE);

        vk::DeviceCreateInfo deviceCI;
        deviceCI.setPNext(&enabledVk13Features)
                .setQueueCreateInfoCount(static_cast<uint32>(vDeviceQueueCIs.size()))
                .setPQueueCreateInfos(vDeviceQueueCIs.data())
                .setEnabledExtensionCount(static_cast<uint32>(vDeviceExtensions.size()))
                .setPpEnabledExtensionNames(vDeviceExtensions.data())
                .setPEnabledFeatures(&enabledVk10Features);
        check(m_PhysicalDevice.createDevice(&deviceCI, GetAllocationCallbacks(), &m_Device));
        volkLoadDevice(m_Device);
        VULKAN_HPP_DEFAULT_DISPATCHER.init(m_Device);

        uint32_t nGraphicsIndex = 0;
        uint32_t nComputeIndex = 0;
        uint32_t nTransferIndex = 0;

        if (m_nComputeQueueFamilyIndex == m_nGraphicsQueueFamilyIndex)
            nComputeIndex = 1;

        if (m_nTransferQueueFamilyIndex == m_nGraphicsQueueFamilyIndex)
            nTransferIndex = 1;

        if (m_nTransferQueueFamilyIndex == m_nComputeQueueFamilyIndex)
            nTransferIndex = nComputeIndex + 1;

        nComputeIndex = std::min(nComputeIndex, vQueueFamProperties[m_nComputeQueueFamilyIndex].queueCount - 1);
        nTransferIndex = std::min(nTransferIndex, vQueueFamProperties[m_nTransferQueueFamilyIndex].queueCount - 1);

        m_Device.getQueue(m_nGraphicsQueueFamilyIndex, nGraphicsIndex, &m_GraphicsQueue);
        m_Device.getQueue(m_nComputeQueueFamilyIndex, nComputeIndex, &m_ComputeQueue);
        m_Device.getQueue(m_nTransferQueueFamilyIndex, nTransferIndex, &m_TransferQueue);

        BASED_ASSERT_FMT(m_GraphicsQueue, "Couldn't get a valid graphics queue for index {}, family {}",
            nGraphicsIndex, m_nGraphicsQueueFamilyIndex);
        BASED_ASSERT_FMT(m_ComputeQueue, "Couldn't get a valid compute queue for index {}, family {}",
            nGraphicsIndex, m_nComputeQueueFamilyIndex);
        BASED_ASSERT_FMT(m_TransferQueue, "Couldn't get a valid transfer queue for index {}, family {}",
            nGraphicsIndex, m_nTransferQueueFamilyIndex);

        // Setup VMA and mem pools
        SetupVMA();
        m_Allocator = s_pAllocatorTemp;
        SetupGraphicsPools();

        // Setup surface
        IWindow* pWindow = Engine::Instance().GetWindow();
        VkSurfaceKHR pSurface = static_cast<VkSurfaceKHR>(WindowFactory::CreateAndGetWindowSurface(pWindow));
        m_Surface = pSurface;

        vk::SurfaceCapabilitiesKHR surfaceCaps{};
        check(m_PhysicalDevice.getSurfaceCapabilitiesKHR(m_Surface, &surfaceCaps));

        // Setup swapchain
        vk::Extent2D swapchainExtent(surfaceCaps.currentExtent);
        if (surfaceCaps.currentExtent.width == 0xFFFFFFFF) {
            // Some platforms (e.g. Wayland) just return 0xFFFFFFFF so we have to set this up manually in that case
            swapchainExtent = vk::Extent2D(
                static_cast<uint32_t>(pWindow->GetSize().x),
                static_cast<uint32_t>(pWindow->GetSize().y)
            );
        }

        constexpr vk::Format imageFormat = vk::Format::eB8G8R8A8Srgb;
        vk::SwapchainCreateInfoKHR swapchainCI;
        swapchainCI.setSurface(m_Surface)
                    .setMinImageCount(surfaceCaps.minImageCount)
                    .setImageFormat(imageFormat)
                    .setImageColorSpace(vk::ColorSpaceKHR::eSrgbNonlinear)
                    .setImageExtent(vk::Extent2D(swapchainExtent.width, swapchainExtent.height))
                    .setImageArrayLayers(1)
                    .setImageUsage(vk::ImageUsageFlagBits::eColorAttachment)
                    .setPreTransform(vk::SurfaceTransformFlagBitsKHR::eIdentity)
                    .setCompositeAlpha(vk::CompositeAlphaFlagBitsKHR::eOpaque)
                    .setPresentMode(vk::PresentModeKHR::eFifo);
        check(m_Device.createSwapchainKHR(&swapchainCI, GetAllocationCallbacks(), &m_Swapchain));

        uint32 nImageCount = 0;
        check(m_Device.getSwapchainImagesKHR(m_Swapchain, &nImageCount, nullptr));
        m_vSwapchainImages.resize(nImageCount);
        check(m_Device.getSwapchainImagesKHR(m_Swapchain, &nImageCount, m_vSwapchainImages.data()));
        m_vSwapchainImageViews.resize(nImageCount);

        vk::ImageViewCreateInfo viewCI{};
        for (size_t i = 0; i < nImageCount; ++i)
        {
            viewCI
                .setImage(m_vSwapchainImages[i])
                .setViewType(vk::ImageViewType::e2D)
                .setFormat(imageFormat)
                .setSubresourceRange(vk::ImageSubresourceRange{
                    vk::ImageAspectFlagBits::eColor,
                    0,
                    1,
                    0,
                    1
                });
            check(m_Device.createImageView(&viewCI, GetAllocationCallbacks(), &m_vSwapchainImageViews[i]));
        }

        vk::SemaphoreCreateInfo semaphoreCI{};
        
        for (auto& m_ImageAcquiredSemaphore : m_ImageAcquiredSemaphores)
        {
            check(GetDevice().createSemaphore(&semaphoreCI, GetAllocationCallbacks(), &m_ImageAcquiredSemaphore));
        }

        m_vRenderCompleteSemaphores.resize(m_vSwapchainImages.size());
        for (auto& semaphore : m_vRenderCompleteSemaphores)
        {
            check(GetDevice().createSemaphore(&semaphoreCI, GetAllocationCallbacks(), &semaphore));
        }

        vk::SemaphoreTypeCreateInfo semaphoreTypeCI{};
        semaphoreTypeCI
            .setSemaphoreType(vk::SemaphoreType::eTimeline)
            .setInitialValue(0);

        vk::SemaphoreCreateInfo timelineCI{};
        timelineCI
            .setPNext(&semaphoreTypeCI)
            .setFlags(vk::SemaphoreCreateFlags());
            
        check(GetDevice().createSemaphore(&timelineCI,
            VulkanGraphicsEngine::GetAllocationCallbacks(), &m_GraphicsTimelineSemaphore.m_Semaphore));
        check(GetDevice().createSemaphore(&timelineCI,
            VulkanGraphicsEngine::GetAllocationCallbacks(), &m_ComputeTimelineSemaphore.m_Semaphore));
        check(GetDevice().createSemaphore(&timelineCI,
            VulkanGraphicsEngine::GetAllocationCallbacks(), &m_TransferTimelineSemaphore.m_Semaphore));
        
        vk::PipelineCacheCreateInfo pipelineCacheCI{};

        if (vfspp::IFilePtr pipelineCache = FileSystem().OpenFile("Vulkan/vkpc.bin", vfspp::IFile::FileMode::Read))
        {
            size_t stSizeBytes = pipelineCache->Size();
            pipelineCacheCI.setInitialDataSize(stSizeBytes);
            std::vector<uint8> data(stSizeBytes);
            pipelineCacheCI.setPInitialData(data.data());
            pipelineCache->Close();
            
            check(m_Device.createPipelineCache(&pipelineCacheCI, GetAllocationCallbacks(), &m_PipelineCache));
        }
    }
    
    void VulkanGraphicsEngine::Shutdown()
    {
        SavePipelineCacheIfNeeded();
        
#ifdef BASED_CONFIG_DEBUG
        m_Instance.destroyDebugUtilsMessengerEXT(m_Messenger, GetAllocationCallbacks());
#endif
    }

    void VulkanGraphicsEngine::FrameSync(const std::array<uint64, 2>& aValues)
    {
        // We don't wait on the transfer queue because we assume that anything that was uploaded on it has
        // already been used, or it's still going and something on a future frame will use it
        std::array<vk::Semaphore, 2> aSemaphores = {
            m_GraphicsTimelineSemaphore.m_Semaphore, m_ComputeTimelineSemaphore.m_Semaphore
        };
        
        vk::SemaphoreWaitInfo waitInfo{};
        waitInfo
            .setSemaphoreCount(2)
            .setPSemaphores(aSemaphores.data())
            .setPValues(aValues.data());
        vk::Result result = GetDevice().waitSemaphores(waitInfo, std::numeric_limits<uint64>::max());

        BASED_ASSERT_FMT(result == vk::Result::eSuccess,
            "Error waiting on semaphores, returned result {}", vk::to_string(result));
    }

    void VulkanGraphicsEngine::BeginRender()
    {
        checkSwapchain(GetDevice().acquireNextImageKHR(m_Swapchain, std::numeric_limits<uint64>::max(),
            m_ImageAcquiredSemaphores[Engine::Instance().GetRenderManager().GetFrameIndex()],
            nullptr, &m_nSwapchainImageIndex));
        
    }

    uint64 VulkanGraphicsEngine::SubmitInternal(const vk::Queue& queue, TimelineSemaphore& semaphore,
                                                const vk::SubmitInfo& submitInfo, const vk::Fence& fence)
    {
        auto result = queue.submit(submitInfo, fence);
        check(result); // For the error
        if (result >= vk::Result::eSuccess)
        {
            semaphore.m_nTimelineValue++;
        }

        return semaphore.m_nTimelineValue;
    }

    void VulkanGraphicsEngine::SetupGraphicsQueueFamily(const std::vector<vk::QueueFamilyProperties>& vQueueFamilyProps)
    {
        for (uint i = 0; i < vQueueFamilyProps.size(); ++i)
        {
            if ((vQueueFamilyProps[i].queueFlags & vk::QueueFlagBits::eGraphics) != vk::QueueFlags{})
            {
                m_nGraphicsQueueFamilyIndex = i;
                break;
            }
        }

        BASED_ASSERT(m_nGraphicsQueueFamilyIndex != kInvalidQueueFamilyIndex, "Could not find a valid graphics queue!");
        
        BASED_ASSERT(PlatformEngine::CanPresentToWindow(m_PhysicalDevice, m_nGraphicsQueueFamilyIndex), "Platform can't present to window!");    
    }
    
    void VulkanGraphicsEngine::SetupComputeQueueFamily(const std::vector<vk::QueueFamilyProperties>& vQueueFamilyProps)
    {
        // Prefer a compute-only queue...
        for (uint i = 0; i < vQueueFamilyProps.size(); ++i)
        {
            const bool bHasGraphics = (vQueueFamilyProps[i].queueFlags & vk::QueueFlagBits::eGraphics) != vk::QueueFlags{};

            const bool bHasCompute = (vQueueFamilyProps[i].queueFlags & vk::QueueFlagBits::eCompute) != vk::QueueFlags{};

            const bool bHasTransfer = (vQueueFamilyProps[i].queueFlags & vk::QueueFlagBits::eTransfer) != vk::QueueFlags{};
            
            if (!bHasGraphics && bHasCompute && !bHasTransfer)
            {
                m_nComputeQueueFamilyIndex = i;
                break;
            }
        }

        if (m_nComputeQueueFamilyIndex != kInvalidQueueFamilyIndex) return;

        // ...or at least one that doesn't also support graphics (so they can be parallelized)...
        for (uint i = 0; i < vQueueFamilyProps.size(); ++i)
        {
            const bool bHasGraphics = (vQueueFamilyProps[i].queueFlags & vk::QueueFlagBits::eGraphics) != vk::QueueFlags{};

            const bool bHasCompute = (vQueueFamilyProps[i].queueFlags & vk::QueueFlagBits::eCompute) != vk::QueueFlags{};

            if (!bHasGraphics && bHasCompute)
            {
                m_nComputeQueueFamilyIndex = i;
                break;
            }
        }

        if (m_nComputeQueueFamilyIndex != kInvalidQueueFamilyIndex) return;

        // ...or just any queue that supports compute.
        for (uint i = 0; i < vQueueFamilyProps.size(); ++i)
        {
            if ((vQueueFamilyProps[i].queueFlags & vk::QueueFlagBits::eCompute) != vk::QueueFlags{})
            {
                m_nComputeQueueFamilyIndex = i;
                break;
            }
        }

        BASED_ASSERT(m_nComputeQueueFamilyIndex != kInvalidQueueFamilyIndex, "Could not find a valid compute queue!");
    }
    
    void VulkanGraphicsEngine::SetupTransferQueueFamily(const std::vector<vk::QueueFamilyProperties>& vQueueFamilyProps)
    {
        // Prefer a transfer-only queue...
        for (uint i = 0; i < vQueueFamilyProps.size(); ++i)
        {
            const bool bHasGraphics = (vQueueFamilyProps[i].queueFlags & vk::QueueFlagBits::eGraphics) != vk::QueueFlags{};

            const bool bHasCompute = (vQueueFamilyProps[i].queueFlags & vk::QueueFlagBits::eCompute) != vk::QueueFlags{};

            const bool bHasTransfer = (vQueueFamilyProps[i].queueFlags & vk::QueueFlagBits::eTransfer) != vk::QueueFlags{};
            
            if (!bHasGraphics && !bHasCompute && bHasTransfer)
            {
                m_nTransferQueueFamilyIndex = i;
                break;
            }
        }

        if (m_nTransferQueueFamilyIndex != kInvalidQueueFamilyIndex) return;

        // ...or at least one that doesn't also support graphics (so they can be parallelized)...
        for (uint i = 0; i < vQueueFamilyProps.size(); ++i)
        {
            const bool bHasGraphics = (vQueueFamilyProps[i].queueFlags & vk::QueueFlagBits::eGraphics) != vk::QueueFlags{};

            const bool bHasTransfer = (vQueueFamilyProps[i].queueFlags & vk::QueueFlagBits::eTransfer) != vk::QueueFlags{};

            if (!bHasGraphics && bHasTransfer)
            {
                m_nTransferQueueFamilyIndex = i;
                break;
            }
        }

        if (m_nTransferQueueFamilyIndex != kInvalidQueueFamilyIndex) return;

        // ...or just any queue that supports transfer.
        for (uint i = 0; i < vQueueFamilyProps.size(); ++i)
        {
            if ((vQueueFamilyProps[i].queueFlags & vk::QueueFlagBits::eTransfer) != vk::QueueFlags{})
            {
                m_nTransferQueueFamilyIndex = i;
                break;
            }
        }

        BASED_ASSERT(m_nTransferQueueFamilyIndex != kInvalidQueueFamilyIndex, "Could not find a valid transfer queue!");
    }

    static std::shared_mutex s_LayoutMutex;
    const vk::PipelineLayout& VulkanGraphicsEngine::GetPipelineLayout(PipelineLayoutDescriptor& desc)
    {
        {
            std::shared_lock lock(s_LayoutMutex);
            
            if (const auto it = m_pipelineLayoutCache.find(desc); it != m_pipelineLayoutCache.end())
            {
                return it->second;
            }
        }

        AllocatorScope ac(ePoolIdentifier::kPersistentPool);

        vk::ShaderStageFlags stageFlags;

        for (const auto& mapping : VulkanShaderStageMap)
        {
            if (HasBit(desc.m_nShaderStage, mapping.engine_value))
            {
                stageFlags |= mapping.api_value;
            }
        }

        vk::PushConstantRange pushConstantRange{};
        pushConstantRange
            .setStageFlags(stageFlags)
            .setSize(static_cast<uint32>(desc.m_stPushConstantsSize));

        vk::PipelineLayoutCreateInfo pipelineLayoutCI{};
        pipelineLayoutCI
            .setPushConstantRangeCount(1)
            .setPPushConstantRanges(&pushConstantRange);
        // TODO: Descriptor set support

        vk::PipelineLayout pipelineLayout;

        auto& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());
        check(GE.GetDevice().createPipelineLayout(&pipelineLayoutCI, GE.GetAllocationCallbacks(), &pipelineLayout));

        {
            std::unique_lock lock(s_LayoutMutex);
            
            auto [it, inserted] = m_pipelineLayoutCache.emplace(desc, pipelineLayout);
            return it->second;
        }
    }

    static std::shared_mutex s_PipelineMutex;
    const vk::Pipeline& VulkanGraphicsEngine::GetPipeline(PipelineDescriptor& desc)
    {
        {
            std::shared_lock lock(s_PipelineMutex);
            
            if (const auto it = m_cachedPipelines.find(desc); it != m_cachedPipelines.end())
            {
                return it->second;
            }
        }

        AllocatorScope ac(ePoolIdentifier::kPersistentPool);

        BASED_ASSERT(!desc.m_vShaderStages.empty(), "No shader stages given, must pass at least one!");

        const VertexInputLayout& inputLayout = desc.m_InputLayout.get();

        PipelineLayoutDescriptor layoutDescriptor;
        for (const auto& stage : desc.m_vShaderStages)
        {
            layoutDescriptor.m_nShaderStage |= stage.m_nShaderStage;
        }
        layoutDescriptor.m_stPushConstantsSize = 128;
        
        const vk::PipelineLayout& pipelineLayout = GetPipelineLayout(layoutDescriptor);

        if (layoutDescriptor.m_nShaderStage == eShaderStage::kCompute)
        {
            vk::PipelineShaderStageCreateInfo computeStageCI{};
            computeStageCI
                .setStage(VulkanShaderStageMap.map(eShaderStage::kCompute))
                .setModule(desc.m_vShaderStages[0].m_Shader.get().GetPlatformShader().GetShaderModule())
                .setPName(desc.m_vShaderStages[0].m_strName.data());
            
            vk::ComputePipelineCreateInfo computePipelineCI{};
            computePipelineCI
                .setStage(computeStageCI)
                .setLayout(pipelineLayout);

            auto computeResult = GetDevice().createComputePipeline(m_PipelineCache, computePipelineCI, GetAllocationCallbacks());
            BASED_ASSERT(computeResult.has_value() && computeResult.result == vk::Result::eSuccess, "Could not create a compute pipeline!");

            {
                std::unique_lock lock(s_PipelineMutex);
                
                if (computeResult.has_value())
                {
                    m_cachedPipelines[desc] = computeResult.value;
                }

                return m_cachedPipelines[desc];
            }
        }

        std::vector<vk::VertexInputBindingDescription> vVertexBindings;
        std::vector<vk::VertexInputAttributeDescription> vVertexAttribs;
        vVertexBindings.resize(inputLayout.m_vVertexStreams.size());
        vVertexAttribs.resize(inputLayout.m_vVertexAttributes.size());

        for (size_t i = 0; i < inputLayout.m_vVertexStreams.size(); ++i)
        {
            auto& vertexBinding = vVertexBindings[i];
            auto& source = inputLayout.m_vVertexStreams[i];

            vertexBinding
                .setBinding(source.m_nBinding)
                .setStride(source.m_stStride)
                .setInputRate(VulkanInputRateMap.map(source.m_nInputRate));
        }

        for (size_t i = 0; i < inputLayout.m_vVertexAttributes.size(); ++i)
        {
            auto& vertexAttrib = vVertexAttribs[i];
            auto& source = inputLayout.m_vVertexAttributes[i];

            vertexAttrib
                .setLocation(source.m_nLocation)
                .setBinding(source.m_nBinding)
                .setFormat(VulkanVertexFormatMap.map(source.m_nFormat))
                .setOffset(static_cast<uint32>(source.m_stOffset));
        }

        vk::PipelineVertexInputStateCreateInfo vertexInputStateCI{};
        vertexInputStateCI
            .setVertexBindingDescriptionCount(static_cast<uint32>(inputLayout.m_vVertexStreams.size()))
            .setPVertexBindingDescriptions(vVertexBindings.data())
            .setVertexAttributeDescriptionCount(static_cast<uint32>(inputLayout.m_vVertexAttributes.size()))
            .setPVertexAttributeDescriptions(vVertexAttribs.data());

        // You can dynamically change primitive types within the class of whatever type you pass, but
        // switching to a different class will create a new pipeline. I.e. if you pass triangle list, you
        // can dynamically switch to triangle fan or strip, but not to points.
        vk::PipelineInputAssemblyStateCreateInfo inputAssemblyStateCI{};
        inputAssemblyStateCI
            .setTopology(VulkanPrimitiveTypeMap.map(desc.m_nPrimitiveType));

        std::vector<vk::PipelineShaderStageCreateInfo> vShaderStages;
        vShaderStages.resize(desc.m_vShaderStages.size());
        for (size_t i = 0; i < desc.m_vShaderStages.size(); ++i)
        {
            auto& shaderStage = vShaderStages[i];
            auto& source = desc.m_vShaderStages[i];

            BASED_ASSERT_FMT(!HasMultipleBits(source.m_nShaderStage),
                "Multiple shader stage bits set for single stage! Value was {}", source.m_nShaderStage);

            shaderStage
                .setStage(VulkanShaderStageMap.map(source.m_nShaderStage))
                .setModule(source.m_Shader.get().GetPlatformShader().GetShaderModule())
                .setPName(source.m_strName.data());
        }

        vk::PipelineViewportStateCreateInfo viewportStateCI{};
        
        constexpr std::array vDynamicStates{
            vk::DynamicState::eViewportWithCount, vk::DynamicState::eScissorWithCount, vk::DynamicState::eStencilReference,
            vk::DynamicState::ePrimitiveTopology, vk::DynamicState::eDepthTestEnable, vk::DynamicState::eCullMode,
            vk::DynamicState::eDepthWriteEnable, vk::DynamicState::eDepthCompareOp, vk::DynamicState::eStencilTestEnable,
            vk::DynamicState::eStencilOp, vk::DynamicState::eDepthBiasEnable, vk::DynamicState::eDepthBias,
            vk::DynamicState::eFrontFace
        };
        vk::PipelineDynamicStateCreateInfo dynamicStateCI{};
        dynamicStateCI
            .setDynamicStateCount(vDynamicStates.size())
            .setPDynamicStates(vDynamicStates.data());

        vk::PipelineDepthStencilStateCreateInfo depthStencilStateCI{};
        depthStencilStateCI
            .front.setCompareMask(0xFF)
                  .setWriteMask(0xFF);
        depthStencilStateCI
            .back.setCompareMask(0xFF)
                 .setWriteMask(0xFF);

        std::vector<vk::Format> vColorFormats;
        vColorFormats.resize(desc.m_vColorAttachmentFormats.size());

        for (size_t i = 0; i < desc.m_vColorAttachmentFormats.size(); ++i)
        {
            vColorFormats[i] = VulkanTextureFormatMap.map(desc.m_vColorAttachmentFormats[i]);
        }
        
        vk::PipelineRenderingCreateInfo renderingCI{};
        renderingCI
            .setColorAttachmentCount(static_cast<uint32>(desc.m_vColorAttachmentFormats.size()))
            .setPColorAttachmentFormats(vColorFormats.empty() ? nullptr : vColorFormats.data())
            .setDepthAttachmentFormat(VulkanTextureFormatMap.map(desc.m_nDepthAttachmentFormat))
            .setStencilAttachmentFormat(VulkanTextureFormatMap.map(desc.m_nStencilAttachmentFormat));

        std::vector<vk::PipelineColorBlendAttachmentState> vBlendAttachments;
        vBlendAttachments.resize(desc.m_vBlendModes.size());

        BASED_ASSERT_FMT(vBlendAttachments.size() == vColorFormats.size(),
            "# of Blend Attachments does not match # of Color Formats! This will cause a validation error!"
            "\nBlend Attachments - {}, Color Formats - {}", vBlendAttachments.size(), vColorFormats.size());

        for (size_t i = 0; i < desc.m_vBlendModes.size(); ++i)
        {
            vBlendAttachments[i] = GetBlendAttachment(desc.m_vBlendModes[i]);
        }

        vk::PipelineColorBlendStateCreateInfo colorBlendStateCI{};
        colorBlendStateCI
            .setAttachmentCount(static_cast<uint32>(desc.m_vBlendModes.size()))
            .setPAttachments(desc.m_vBlendModes.empty() ? nullptr : vBlendAttachments.data());

        vk::PipelineRasterizationStateCreateInfo rasterizationStateCI{};
        rasterizationStateCI
            .setLineWidth(desc.m_fLineWidth)
            .setPolygonMode(VulkanPolygonModeMap.map(desc.m_nPolygonMode));

        vk::PipelineMultisampleStateCreateInfo multisampleState{};
        multisampleState
            .setRasterizationSamples(VulkanAntiAliasModeMap.map(desc.m_nAntiAliasingMode));
        
        vk::GraphicsPipelineCreateInfo pipelineCI{};
        pipelineCI
            .setPNext(&renderingCI)
            .setStageCount(static_cast<uint32>(vShaderStages.size()))
            .setPStages(vShaderStages.data())
            .setPVertexInputState(&vertexInputStateCI)
            .setPInputAssemblyState(&inputAssemblyStateCI)
            .setPViewportState(&viewportStateCI)
            .setPRasterizationState(&rasterizationStateCI)
            .setPMultisampleState(&multisampleState)
            .setPDepthStencilState(&depthStencilStateCI)
            .setPColorBlendState(&colorBlendStateCI)
            .setPDynamicState(&dynamicStateCI)
            .setLayout(pipelineLayout);
        
        {
            std::unique_lock lock(s_PipelineMutex);
            
            auto result = GetDevice().createGraphicsPipeline(m_PipelineCache, pipelineCI, GetAllocationCallbacks());
            BASED_ASSERT(result.has_value() && result.result == vk::Result::eSuccess, "Could not create graphics pipeline!");

            if (result.has_value())
            {
                auto [it, inserted] = m_cachedPipelines.emplace(desc, result.value);
                return it->second;
            }
        }

        BASED_ASSERT(false, "This should be impossible to reach.");
        return m_cachedPipelines[desc];
    }

    void VulkanGraphicsEngine::SavePipelineCacheIfNeeded() const
    {
        if (vfspp::IFilePtr pipelineCache = FileSystem().OpenFile("Vulkan/vkpc.bin", vfspp::IFile::FileMode::Read))
        {
            size_t stSizeBytes = pipelineCache->Size();
            size_t stCurrentSize = 0;
            check(m_Device.getPipelineCacheData(m_PipelineCache, &stCurrentSize, nullptr));

            pipelineCache->Close();
            pipelineCache = FileSystem().OpenFile("Vulkan/vkpc.bin",
                vfspp::IFile::FileMode::Write | vfspp::IFile::FileMode::Truncate);
            
            if (stCurrentSize > stSizeBytes)
            {
                std::vector<uint8> data(stCurrentSize);
                check(m_Device.getPipelineCacheData(m_PipelineCache, &stCurrentSize, data.data()));
                pipelineCache->Write(data);
                pipelineCache->Close();
            }
        }
    }
}
