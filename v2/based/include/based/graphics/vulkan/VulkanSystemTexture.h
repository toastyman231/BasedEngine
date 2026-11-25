#pragma once
#include <vulkan/vulkan.hpp>

#include "../../memory/MemoryPoolHeader.h"
#include "../../core/EnumMap.h"
#include "../TextureEnums.h"

namespace based
{
    class TextureBuilder;
    
    class VulkanSystemTexture final : public NonCopyable, public MemoryPoolPrivateAccess
    {
        friend class ResourceManager;
    public:

        const vk::ImageView* GetView() const { return &m_View; }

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
    };
}
