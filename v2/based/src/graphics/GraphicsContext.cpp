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

    void IGraphicsContext::SuspendCurrentRenderPass()
    {
        BASED_ASSERT_FMT(!m_RenderPassStack.empty() && m_bInRenderPass,
            "No render passes to suspend (there are {}), or we're not in a render pass ({})!",
            m_RenderPassStack.size(), m_bInRenderPass ? "we are" : "we are not");
        if (m_RenderPassStack.empty() || !m_bInRenderPass) return;

        StopCurrentRenderPass();
        m_bInRenderPass = false; // Just in case the above didn't set it
    }
    
    void IGraphicsContext::ResumeCurrentRenderPass()
    {
        BASED_ASSERT_FMT(!m_RenderPassStack.empty() && !m_bInRenderPass,
            "No render passes to suspend (there are {}), or we're already in a render pass ({})!",
            m_RenderPassStack.size(), m_bInRenderPass ? "we are" : "we are not");
        if (m_RenderPassStack.empty() || m_bInRenderPass) return;

        ResumeRenderPass(m_RenderPassStack.back());
        m_bInRenderPass = true; // Just in case the above didn't set it
    }
}
