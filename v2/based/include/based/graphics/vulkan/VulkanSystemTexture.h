#pragma once
#include <vulkan/vulkan.hpp>

#include "VulkanGraphicsEngine.h"
#include "../../memory/MemoryPoolHeader.h"
#include "../../core/EnumMap.h"
#include "../TextureEnums.h"

namespace based
{
    class TextureBuilder;
    enum class eQueueType : uint8;
    
    class VulkanSystemTexture final : public NonCopyable, public MemoryPoolPrivateAccess
    {
        friend class ResourceManager;
        friend class VulkanGraphicsContext;
    public:

        const vk::Image*     GetImage() const { return m_pImage; }
        const vk::ImageView* GetView() const { return &m_View; }
        vk::PipelineStageFlags2 GetCurrentStage() const { return m_nCurrentStage; }
        vk::AccessFlags2 GetCurrentAccess() const { return m_nCurrentAccess; }
        vk::ImageLayout GetCurrentLayout() const { return m_nCurrentLayout; }

        static vk::ImageAspectFlags GetImageAspectFromFlags(eTextureFlags flags);

    private:
        VulkanSystemTexture() = default;
        ~VulkanSystemTexture() = default;

        static VulkanSystemTexture* AllocateSystemTexture(const TextureBuilder& textureBuilder);
        
        vk::Image* FindOrCreateAllocation(const TextureBuilder& textureBuilder);

        // Multiple textures can reference the same image
        vk::Image* m_pImage = nullptr;
        vk::ImageView m_View = nullptr;
        // The image's actual address for CPU-visible memory. For device-local it's only used to get the VMA alloc info.
        void* m_pBaseAddress = nullptr;

        vk::PipelineStageFlags2 m_nCurrentStage = vk::PipelineStageFlagBits2::eNone;
        vk::AccessFlags2 m_nCurrentAccess = vk::AccessFlagBits2::eNone;
        vk::ImageLayout m_nCurrentLayout = vk::ImageLayout::eUndefined;
        eQueueType m_nCurrentQueueType = eQueueType::kNone;
    };
}
