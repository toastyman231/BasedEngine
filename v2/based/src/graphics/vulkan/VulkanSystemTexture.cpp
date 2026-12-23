#include "pch.h"
#include "graphics/vulkan/VulkanSystemTexture.h"

#include "Engine.h"
#include "graphics/Texture.h"
#include "graphics/RenderManager.h"
#include "graphics/vulkan/VulkanPoolAllocator.h"

#include <vulkan/vulkan.hpp>

#include "core/stdx.h"
#include "graphics/Helpers.h"
#include "graphics/vulkan/VulkanEnumMappings.h"
#include "graphics/vulkan/VulkanGraphicsEngine.h"

namespace based
{
    static std::unordered_map<UUID, vk::Image> s_imageAllocationMap;
    static std::shared_mutex s_imageAllocationMutex;

    vk::ImageAspectFlags VulkanSystemTexture::GetImageAspectFromFlags(eTextureFlags flags)
    {
        vk::ImageAspectFlags nImageAspect;
        if (HasBit(flags, eTextureFlags::kDepthOnly))
        {
            nImageAspect |= vk::ImageAspectFlagBits::eDepth;
        }
        if (HasBit(flags, eTextureFlags::kStencilOnly))
        {
            nImageAspect |= vk::ImageAspectFlagBits::eStencil;
        }
        if (!HasBit(flags, eTextureFlags::kDepthStencil))
        {
            nImageAspect |= vk::ImageAspectFlagBits::eColor;
        }

        return nImageAspect;
    }

    VulkanSystemTexture* VulkanSystemTexture::AllocateSystemTexture(const TextureBuilder& textureBuilder)
    {
        VulkanSystemTexture* pSysTex = new VulkanSystemTexture();

        pSysTex->m_pImage = pSysTex->FindOrCreateAllocation(textureBuilder);

        vk::ImageAspectFlags nImageAspect = GetImageAspectFromFlags(textureBuilder.m_nFlags);

        auto& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());
        
        vk::ImageViewCreateInfo viewCI{};
        viewCI
            .setImage(*pSysTex->m_pImage)
            .setViewType(VulkanTextureTypeMap.map(textureBuilder.m_eTextureType))
            .setFormat(VulkanTextureFormatMap.map(textureBuilder.m_eFormat))
            .setSubresourceRange(vk::ImageSubresourceRange{
                nImageAspect,
                0,
                vk::RemainingMipLevels,
                0,
                vk::RemainingArrayLayers
            });
        check(GE.GetDevice().createImageView(&viewCI, GE.GetAllocationCallbacks(), &pSysTex->m_View));

        return pSysTex;
    }

    vk::Image* VulkanSystemTexture::FindOrCreateAllocation(const TextureBuilder& textureBuilder)
    {
        {
            std::shared_lock lock(s_imageAllocationMutex);
            if (s_imageAllocationMap.contains(textureBuilder.GetUUID()))
            {
                return &s_imageAllocationMap[textureBuilder.GetUUID()];
            }
        }
        
        vk::SampleCountFlagBits nSampleCount;
        switch (Engine::Instance().GetRenderManager().GetAntiAliasingMode())
        {
        case eAntiAliasingMode::kNone:
            nSampleCount = vk::SampleCountFlagBits::e1;
            break;
        case eAntiAliasingMode::kMSAA2x:
            nSampleCount = vk::SampleCountFlagBits::e2;
            break;
        case eAntiAliasingMode::kMSAA4x:
            nSampleCount = vk::SampleCountFlagBits::e4;
            break;
        case eAntiAliasingMode::kMSAA8x:
            nSampleCount = vk::SampleCountFlagBits::e8;
            break;
        }

        vk::ImageUsageFlags nUsage =
            vk::ImageUsageFlagBits::eTransferSrc | vk::ImageUsageFlagBits::eTransferDst | vk::ImageUsageFlagBits::eSampled;
        if (HasBit(textureBuilder.m_nFlags, eTextureFlags::kDepthStencil)
                    || HasBit(textureBuilder.m_nFlags, eTextureFlags::kDepthOnly)
                    || HasBit(textureBuilder.m_nFlags, eTextureFlags::kStencilOnly))
        {
            nUsage |= vk::ImageUsageFlagBits::eDepthStencilAttachment;
            nUsage &= ~vk::ImageUsageFlagBits::eTransferDst;
        } else if (HasBit(textureBuilder.m_nFlags, eTextureFlags::kStorage))
        {
            nUsage |= vk::ImageUsageFlagBits::eStorage;
        } else if (HasBit(textureBuilder.m_nFlags, eTextureFlags::kRenderTarget))
        {
            nUsage |= vk::ImageUsageFlagBits::eColorAttachment;
            nUsage &= ~vk::ImageUsageFlagBits::eTransferDst;
        }

        vk::ImageCreateInfo imageCI{};
        imageCI
            .setImageType(VulkanAltTextureTypeMap.map(textureBuilder.m_eTextureType))
            .setFormat(VulkanTextureFormatMap.map(textureBuilder.m_eFormat))
            .setExtent(vk::Extent3D{
                textureBuilder.m_nWidth,
                textureBuilder.m_nHeight,
                textureBuilder.m_nDepth})
            .setMipLevels(textureBuilder.m_nNumMips)
            .setArrayLayers(textureBuilder.m_nLayers)
            .setSamples(nSampleCount)
            .setTiling(
                HasBit(textureBuilder.m_nFlags, eTextureFlags::kTiled)
                ? vk::ImageTiling::eOptimal
                : vk::ImageTiling::eLinear)
            .setUsage(nUsage)
            .setInitialLayout(vk::ImageLayout::eUndefined);

        vk::Image* pImage = nullptr;
        {
            AllocatorScope ac(ePoolIdentifier::kPersistentPool);
            std::unique_lock lock(s_imageAllocationMutex);
            s_imageAllocationMap[textureBuilder.GetUUID()] = nullptr;
            pImage = &s_imageAllocationMap[textureBuilder.GetUUID()];
        }

        auto& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());
        check(GE.GetDevice().createImage(&imageCI, GE.GetAllocationCallbacks(), pImage));

        vk::MemoryRequirements memRequirements;
        GE.GetDevice().getImageMemoryRequirements(*pImage, &memRequirements);

        m_pBaseAddress = MemoryManager::GraphicsMemAlign(memRequirements.size, memRequirements.alignment);
        BASED_ASSERT(m_pBaseAddress, "Could not allocate graphics memory!");
        if (!m_pBaseAddress) return nullptr;

        VulkanPoolAllocator* pAllocator = dynamic_cast<VulkanPoolAllocator*>(GetAllocator(*g_pCurrentGraphicsPool));
        vk::DeviceMemory gpuBaseAddress = pAllocator->GetBaseGPUAddress();
        vk::DeviceSize gpuBaseOffset    = pAllocator->GetGPUBaseOffset();
        auto maybeHeader = pAllocator->FindHeader(m_pBaseAddress);
        BASED_ASSERT(maybeHeader.has_value(), "");
        if (!maybeHeader.has_value()) return nullptr;

        const VulkanPoolAllocator::Header* pAllocHeader = maybeHeader.value();
        
        VmaVirtualAllocationInfo allocInfo{};
        pAllocator->GetAllocationInfo(pAllocHeader->m_Alloc, &allocInfo);

        vk::DeviceSize allocOffset = allocInfo.offset;

        GE.GetDevice().bindImageMemory(*pImage, gpuBaseAddress, gpuBaseOffset + allocOffset);

        return pImage;
    }
}
