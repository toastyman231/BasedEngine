#pragma once

#include "TextureEnums.h"

namespace based
{
    class IGraphicsEngine : public NonCopyable
    {
        friend class RenderManager;
    public:
        virtual ~IGraphicsEngine() = default;

        virtual void* GetGlobalInstance() const = 0;
        virtual eTextureFormat GetRenderTargetFormat() const = 0;
        virtual eTextureFormat GetDepthFormat() const = 0;

        bool IsReverseZ() const
        {
            return GetDepthFormat() == eTextureFormat::kD32_SFLOAT_S8_UINT || GetDepthFormat() == eTextureFormat::kD32_SFLOAT;
        }

        bool IsCombinedDepthStencilFormat() const
        {
            return GetDepthFormat() == eTextureFormat::kD32_SFLOAT_S8_UINT || GetDepthFormat() == eTextureFormat::kD24_UNORM_S8_UINT;
        }
        
        // TODO: Everything
    protected:
        IGraphicsEngine() = default;
    private:
        virtual void Initialize() = 0;
        virtual void Shutdown() = 0;

        virtual void FrameSync(const std::array<uint64, 2>& aValues) = 0;
        virtual void BeginRender() = 0;
    };
}

#ifdef BASED_USE_VULKAN
#include "vulkan/VulkanGraphicsEngine.h"
#else
#error "No graphics API specified for this platform!"
#endif