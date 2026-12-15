#pragma once
#include "../RenderTarget.h"
#include "VulkanGraphicsContext.h"

namespace based
{
    class RenderTarget final : public BaseRenderTarget
    {
    public:
        ~RenderTarget() override = default;

        void BeginRender(std::optional<std::bitset<kMaxColorAttachments + 1>> clearFlags = std::nullopt) override;
        void EndRender() override;
        void Clear() override;

    private:
        std_p::vector<vk::RenderingAttachmentInfo> m_vRenderInfo;
        BeginRenderInfo m_CachedBeginRenderInfo{};
    };
}
