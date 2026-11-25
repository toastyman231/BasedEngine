#pragma once

#include <Volk/volk.h>
#include <vulkan/vulkan.hpp>
#include <vma/vk_mem_alloc.h>

#include "../../core/EnumMap.h"
#include "../GraphicsEngine.h"
#include "../RenderManager.h"
#include "../Pipeline.h"

namespace based {
    enum class eQueueType : uint8;
}

namespace based
{
    constexpr uint32 kInvalidMemoryTypeIndex = std::numeric_limits<uint32>::max();
    
    class VulkanGraphicsEngine final : public IGraphicsEngine
    {
        friend class RenderManager;
        friend class VulkanPoolAllocator;

        static constexpr uint32 kInvalidQueueFamilyIndex = std::numeric_limits<uint32>::max();
    public:

        void SubmitTransfer(const vk::SubmitInfo& submitInfo, const vk::Fence& fence = {}) const;

        void* GetGlobalInstance() const override { return m_Instance; }

        const vk::Device& GetDevice() const { return m_Device; }
        const vk::PhysicalDevice& GetPhysicalDevice() const { return m_PhysicalDevice; }
        
        static const vk::AllocationCallbacks* GetAllocationCallbacks();
        static vk::DeviceSize GetMaxHeapSizeForMemoryType(uint32 nMemoryTypeIndex);
        static vk::DeviceSize GetCurrentHeapSizeForMemoryType(uint32 nMemoryTypeIndex);
        static void LogAllHeaps();

        eTextureFormat GetDepthFormat() const override;

        uint32 GetQueueFamilyIndexForType(eQueueType nType) const;
        uint32 GetGraphicsQueueFamilyIndex() const { return m_nGraphicsQueueFamilyIndex; }
        uint32 GetComputeQueueFamilyIndex() const { return m_nComputeQueueFamilyIndex; }
        uint32 GetTransferQueueFamilyIndex() const { return m_nTransferQueueFamilyIndex; }
        uint32 GetNumUniqueQueueFamilies() const { return m_nNumUniqueQueueFamilies; }
        
    private:
        VulkanGraphicsEngine() = default;
        void Initialize() override;
        void Shutdown() override;

        void SetupGraphicsQueueFamily(const std::vector<vk::QueueFamilyProperties>& vQueueFamilyProps);
        void SetupComputeQueueFamily(const std::vector<vk::QueueFamilyProperties>& vQueueFamilyProps);
        void SetupTransferQueueFamily(const std::vector<vk::QueueFamilyProperties>& vQueueFamilyProps);

        const vk::PipelineLayout& GetPipelineLayout(PipelineLayoutDescriptor& desc);
        const vk::Pipeline& GetPipeline(PipelineDescriptor& desc);

        std::unordered_map<PipelineLayoutDescriptor, vk::PipelineLayout> m_pipelineLayoutCache;
        std::unordered_map<PipelineDescriptor, vk::Pipeline> m_cachedPipelines;

        std::vector<vk::Image> m_vSwapchainImages;
        std::vector<vk::ImageView> m_vSwapchainImageViews;

        std::vector<vk::Semaphore> m_vRenderCompleteSemaphores;
        std::array<vk::Semaphore, RenderManager::kFramesInFlight> m_ImageAcquiredSemaphores;

        VmaAllocator m_Allocator = nullptr;

        vk::Instance m_Instance = nullptr;
        vk::PhysicalDevice m_PhysicalDevice = nullptr;
        vk::Device m_Device = nullptr;
        vk::Queue m_GraphicsQueue = nullptr;
        vk::Queue m_ComputeQueue = nullptr;
        vk::Queue m_TransferQueue = nullptr;
        vk::SurfaceKHR m_Surface = nullptr;
        vk::SwapchainKHR m_Swapchain = nullptr;
        vk::PipelineCache m_PipelineCache = nullptr;

#ifdef BASED_CONFIG_DEBUG
        vk::DebugUtilsMessengerEXT m_Messenger = nullptr;
#endif

        uint32 m_nGraphicsQueueFamilyIndex = kInvalidQueueFamilyIndex;
        uint32 m_nComputeQueueFamilyIndex = kInvalidQueueFamilyIndex;
        uint32 m_nTransferQueueFamilyIndex = kInvalidQueueFamilyIndex;
        uint32 m_nNumUniqueQueueFamilies = 0;
    };

    using PlatformGraphicsEngine = VulkanGraphicsEngine;

    enum class eQueueType : uint8
    {
        kNone,
        kGraphics,
        kCompute,
        kTransfer
    };

    inline VulkanGraphicsEngine& GetVulkanEngine(IGraphicsEngine& graphicsEngine)
    {
        static VulkanGraphicsEngine& vulkanEngine = dynamic_cast<VulkanGraphicsEngine&>(graphicsEngine);

        return vulkanEngine;
    }
}
