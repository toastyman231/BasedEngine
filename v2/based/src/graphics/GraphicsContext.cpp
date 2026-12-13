#include "pch.h"
#include "graphics/GraphicsContext.h"
#include "graphics/GraphicsPlatformImpl.h"

namespace based
{
    void IGraphicsContext::BeginRenderPass(const BeginRenderInfo& renderInfo)
    {
        if (!m_RenderPassStack.empty()) SuspendCurrentRenderPass();

        m_RenderPassStack.emplace_back(renderInfo);

        StartRenderPass(m_RenderPassStack.back());
    }

    void IGraphicsContext::EndRenderPass()
    {
        StopCurrentRenderPass();

        m_RenderPassStack.pop_back();

        if (!m_RenderPassStack.empty()) ResumeRenderPass(m_RenderPassStack.back());
    }
}
