#pragma once
#include "Texture.h"
#include "../core/Handle.h"

namespace based
{
    class BaseRenderTarget : public NonCopyable
    {
    public:
        static constexpr size_t kMaxColorAttachments = 8;

        virtual ~BaseRenderTarget() = default;

        BaseRenderTarget& AddAttachment(const Handle<Texture>& hTexture)
        {
            BASED_ASSERT(hTexture, "Don't bind a null texture to a RenderTarget!");
            if (!hTexture) return *this;
            BASED_ASSERT_FMT(m_stNumColorAttachments < kMaxColorAttachments,
                "Cannot insert a texture at index {}! Max is {}!", m_stNumColorAttachments, kMaxColorAttachments);
            if (m_stNumColorAttachments >= kMaxColorAttachments) return *this;
            
            m_aColorAttachments[m_stNumColorAttachments++] = hTexture;
            m_bBeginRenderInfoDirty = true;
            return *this;
        }

        BaseRenderTarget& AddDepthStencilAttachment(const Handle<Texture>& hTexture)
        {
            BASED_ASSERT(hTexture, "Don't bind a null texture to a RenderTarget!");
            if (!hTexture) return *this;

            if (m_hDepthStencilAttachment)
                BASED_WARN("Overwriting existing depth/stencil attachment {}!", m_hDepthStencilAttachment->GetName());

            m_hDepthStencilAttachment = hTexture;
            m_bBeginRenderInfoDirty = true;
            return *this;
        }
        
        const Handle<Texture>& GetFramebuffer(size_t nIndex = 0) const
        {
            BASED_ASSERT_FMT(nIndex < kMaxColorAttachments, "Index {} is out of bounds 0-{}!", nIndex, kMaxColorAttachments - 1);
            BASED_ASSERT_FMT(nIndex < m_aColorAttachments.size(), "Index {} is out of bounds 0-{}!", nIndex, m_aColorAttachments.size() - 1);
            if (nIndex >= kMaxColorAttachments || nIndex >= m_aColorAttachments.size()) return Handle<Texture>::Null();
            return m_aColorAttachments[nIndex];
        }
        const Handle<Texture>& GetDepthStencilFramebuffer() const { return m_hDepthStencilAttachment; }

        Vec2 GetSize(size_t nIndex = 0) const
        {
            BASED_ASSERT_FMT(nIndex < kMaxColorAttachments, "Index {} is out of bounds 0-{}!", nIndex, kMaxColorAttachments - 1);
            BASED_ASSERT_FMT(nIndex < m_aColorAttachments.size(), "Index {} is out of bounds 0-{}!", nIndex, m_aColorAttachments.size() - 1);
            BASED_ASSERT(!m_aColorAttachments.empty(), "No color attachments! You need to add some!");
            if (nIndex >= kMaxColorAttachments || nIndex >= m_aColorAttachments.size()) return Vec2(0, 0);
            return m_aColorAttachments[nIndex]->GetSize();
        }

        Vec2 GetDepthStencilSize() const
        {
            BASED_ASSERT(m_hDepthStencilAttachment, "RenderTarget does not have a depth/stencil texture!");
            if (!m_hDepthStencilAttachment) return Vec2(0, 0);
            return m_hDepthStencilAttachment->GetSize();
        }

        void SetClearColor(const Color& clearColor) { m_clearColor = clearColor; m_bBeginRenderInfoDirty = true; }
        Color GetClearColor() const { return m_clearColor; }

        virtual void BeginRender(std::optional<std::bitset<kMaxColorAttachments + 1>> clearFlags = std::nullopt) = 0;
        virtual void EndRender() = 0;

        virtual void Clear() = 0;

    protected:
        
        std::array<Handle<Texture>, kMaxColorAttachments> m_aColorAttachments{};
        Handle<Texture> m_hDepthStencilAttachment = Handle<Texture>::Null();
        Color m_clearColor = {0.f, 0.f, 0.f, 1.f};
        size_t m_stNumColorAttachments = 0;
        std::bitset<kMaxColorAttachments + 1> m_lastClearFlags = std::bitset<kMaxColorAttachments + 1>{}.set();
        bool m_bBeginRenderInfoDirty = true;
    };
}
