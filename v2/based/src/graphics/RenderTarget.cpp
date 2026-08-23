#include "pch.h"
#include "graphics/RenderTarget.h"

namespace based
{
    void RenderTarget::CreateFrom(const Handle<Texture>& hFramebuffer)
    {
        if (hFramebuffer)
        {
            m_hFramebuffer = hFramebuffer;
        }

        // TODO: If a null handle is passed in, create the RT from the latest swapchain image instead
    }
}
