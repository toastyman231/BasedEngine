#pragma once
#include "../core/Handle.h"

namespace based
{
    class RenderTarget final : public NonCopyable
    {
    public:

        void CreateFrom(const Handle<Texture>& hFramebuffer);

        Handle<Texture> GetFramebuffer() const { return m_hFramebuffer; }

        void BeginRender(bool bClear = true);
        void EndRender();

    private:
        
        Handle<Texture> m_hFramebuffer = Handle<Texture>::Null();
    };
}
