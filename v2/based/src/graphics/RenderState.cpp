#include "pch.h"
#include "graphics/RenderState.h"

#include "Engine.h"
#include "core/Window.h"
#include "graphics/GraphicsContext.h"
#include "graphics/GraphicsEngine.h"

namespace based
{
    void RenderState::PushInitialState()
    {
        PushMarker();
        auto size = Engine::Instance().GetWindow()->GetSize();
        SetViewport(Viewport(0, 0, static_cast<float>(size.x), static_cast<float>(size.y)));
        SetScissor(Rect(0, 0, size.x, size.y));
        SetStencilReference(0);
        SetPrimitiveType(ePrimitiveType::kTriangleList);
        SetEnableDepthTest(true);
        SetCullMode(eCullMode::kBack);
        SetEnableDepthWrites(true);
        SetDepthCompareOp(Engine::Instance().GetGraphicsEngine().IsReverseZ()
            ? eCompareOperation::kGreater
            : eCompareOperation::kLessEqual);
        SetEnableStencilTest(false);
        SetStencilOp({{eStencilOp::kKeep, eStencilOp::kKeep, eStencilOp::kKeep}, eCompareOperation::kAlways});
        SetEnableDepthBias(false);
        SetDepthBias({0.f, 0.f, 0.f});
        SetFrontFace(eFrontFace::kCounterClockwise);
        SetBlendMode(eBlendMode::kOpaque);
        SetPolygonMode(ePolygonMode::kFill);
    }

    void RenderState::PushMarker()
    {
        if (m_MarkerStack.empty())
        {
            // If we have no markers yet, put in a blank one
            m_MarkerStack.emplace();
        } else
        {
            m_MarkerStack.emplace(std::in_place);
        }

        if (m_MarkerStack.top())
        {
            std::span<size_t> markers = *m_MarkerStack.top();
            markers[kViewportIndex] = m_ViewportStack.size();
            markers[kScissorIndex] = m_ScissorStack.size();
            markers[kStencilRefIndex] = m_StencilReferenceStack.size();
            markers[kPrimTypeIndex] = m_PrimitiveTypeStack.size();
            markers[kEnableDepthTestIndex] = m_EnableDepthTestStack.size();
            markers[kCullModeIndex] = m_CullModeStack.size();
            markers[kEnableDepthWriteIndex] = m_EnableDepthWriteStack.size();
            markers[kDepthCompareIndex] = m_DepthCompareOpStack.size();
            markers[kEnableStencilIndex] = m_EnableStencilTestStack.size();
            markers[kStencilOpIndex] = m_StencilOpStack.size();
            markers[kEnableDepthBiasIndex] = m_EnableDepthBiasStack.size();
            markers[kDepthBiasIndex] = m_DepthBiasStack.size();
            markers[kFrontFaceIndex] = m_FrontFaceStack.size();
            markers[kBlendModeIndex] = m_BlendModeStack.size();
            markers[kPolygonModeIndex] = m_PolygonModeStack.size();
        }

        m_ViewportStack.emplace();
        m_ScissorStack.emplace();
        m_StencilReferenceStack.emplace();
        m_PrimitiveTypeStack.emplace();
        m_EnableDepthTestStack.emplace();
        m_CullModeStack.emplace();
        m_EnableDepthWriteStack.emplace();
        m_DepthCompareOpStack.emplace();
        m_EnableStencilTestStack.emplace();
        m_StencilOpStack.emplace();
        m_EnableDepthBiasStack.emplace();
        m_DepthBiasStack.emplace();
        m_FrontFaceStack.emplace();
        m_BlendModeStack.emplace();
        m_PolygonModeStack.emplace();
    }
    
    void RenderState::PopToMarker()
    {
        BASED_ASSERT(!m_MarkerStack.empty(), "Can't pop nothing!");
        if (m_MarkerStack.empty()) return;

        if (m_MarkerStack.top())
        {
            std::span<size_t> markers = *m_MarkerStack.top();
            PopToMarkerHelper(m_ViewportStack, markers[kViewportIndex]);
            PopToMarkerHelper(m_ScissorStack, markers[kScissorIndex]);
            PopToMarkerHelper(m_StencilReferenceStack, markers[kStencilRefIndex]);
            PopToMarkerHelper(m_PrimitiveTypeStack, markers[kPrimTypeIndex]);
            PopToMarkerHelper(m_EnableDepthTestStack, markers[kEnableDepthTestIndex]);
            PopToMarkerHelper(m_CullModeStack, markers[kCullModeIndex]);
            PopToMarkerHelper(m_EnableDepthWriteStack, markers[kEnableDepthWriteIndex]);
            PopToMarkerHelper(m_DepthCompareOpStack, markers[kDepthCompareIndex]);
            PopToMarkerHelper(m_EnableStencilTestStack, markers[kEnableStencilIndex]);
            PopToMarkerHelper(m_StencilOpStack, markers[kStencilOpIndex]);
            PopToMarkerHelper(m_EnableDepthBiasStack, markers[kEnableDepthBiasIndex]);
            PopToMarkerHelper(m_DepthBiasStack, markers[kDepthBiasIndex]);
            PopToMarkerHelper(m_FrontFaceStack, markers[kFrontFaceIndex]);
            PopToMarkerHelper(m_BlendModeStack, markers[kBlendModeIndex]);
            PopToMarkerHelper(m_PolygonModeStack, markers[kPolygonModeIndex]);

            SetViewport(*m_ViewportStack.top());
            SetScissor(*m_ScissorStack.top());
            SetStencilReference(*m_StencilReferenceStack.top());
            SetPrimitiveType(*m_PrimitiveTypeStack.top());
            SetEnableDepthTest(*m_EnableDepthTestStack.top());
            SetCullMode(*m_CullModeStack.top());
            SetEnableDepthWrites(*m_EnableDepthWriteStack.top());
            SetDepthCompareOp(*m_DepthCompareOpStack.top());
            SetEnableStencilTest(*m_EnableStencilTestStack.top());
            SetStencilOp(*m_StencilOpStack.top());
            SetEnableDepthBias(*m_EnableDepthBiasStack.top());
            SetDepthBias(*m_DepthBiasStack.top());
            SetFrontFace(*m_FrontFaceStack.top());
            SetBlendMode(*m_BlendModeStack.top());
            SetPolygonMode(*m_PolygonModeStack.top());

            m_MarkerStack.pop();
        } else
        {
            BASED_WARN("Trying to pop to marker, but there is no marker to pop to!");
        }
    }

    void RenderState::Clear()
    {
        m_ViewportStack = {};
        m_ScissorStack = {};
        m_StencilReferenceStack = {};
        m_PrimitiveTypeStack = {};
        m_EnableDepthTestStack = {};
        m_CullModeStack = {};
        m_EnableDepthWriteStack = {};
        m_DepthCompareOpStack = {};
        m_EnableStencilTestStack = {};
        m_StencilOpStack = {};
        m_EnableDepthBiasStack = {};
        m_DepthBiasStack = {};
        m_FrontFaceStack = {};
        m_BlendModeStack = {};
        m_PolygonModeStack = {};
        
        m_MarkerStack = {};
    }

    void RenderState::SetViewport(const Viewport& viewport)
    {
        m_ViewportStack.top().emplace(viewport);
        Engine::Instance().GetRenderManager().GetGraphicsContext().SetViewport(viewport);
    }
    
    void RenderState::SetScissor(const Rect& scissor)
    {
        m_ScissorStack.top().emplace(scissor);
        Engine::Instance().GetRenderManager().GetGraphicsContext().SetScissor(scissor);
    }
    
    void RenderState::SetStencilReference(uint32 nRef)
    {
        m_StencilReferenceStack.top().emplace(nRef);
        Engine::Instance().GetRenderManager().GetGraphicsContext().SetStencilReference(nRef);
    }

    void RenderState::SetPrimitiveType(ePrimitiveType nPrimitiveType)
    {
        m_PrimitiveTypeStack.top().emplace(nPrimitiveType);
        Engine::Instance().GetRenderManager().GetGraphicsContext().SetPrimitiveType(nPrimitiveType);
    }

    void RenderState::SetEnableDepthTest(bool bEnable)
    {
        m_EnableDepthTestStack.top().emplace(bEnable);
        Engine::Instance().GetRenderManager().GetGraphicsContext().SetEnableDepthTest(bEnable);
    }
    
    void RenderState::SetCullMode(eCullMode nCullMode)
    {
        m_CullModeStack.top().emplace(nCullMode);
        Engine::Instance().GetRenderManager().GetGraphicsContext().SetCullMode(nCullMode);
    }
    
    void RenderState::SetEnableDepthWrites(bool bEnable)
    {
        m_EnableDepthWriteStack.top().emplace(bEnable);
        Engine::Instance().GetRenderManager().GetGraphicsContext().SetEnableDepthWrites(bEnable);
    }
    
    void RenderState::SetDepthCompareOp(eCompareOperation nCompareOp)
    {
        m_DepthCompareOpStack.top().emplace(nCompareOp);
        Engine::Instance().GetRenderManager().GetGraphicsContext().SetDepthCompareOp(nCompareOp);
    }
    
    void RenderState::SetEnableStencilTest(bool bEnable)
    {
        m_EnableStencilTestStack.top().emplace(bEnable);
        Engine::Instance().GetRenderManager().GetGraphicsContext().SetEnableStencilTest(bEnable);
    }
    
    void RenderState::SetStencilOp(const std::pair<std::array<eStencilOp, 3>, eCompareOperation>& stencilOp)
    {
        m_StencilOpStack.top().emplace(stencilOp);
        Engine::Instance().GetRenderManager().GetGraphicsContext().SetStencilOp(stencilOp);
    }
    
    void RenderState::SetEnableDepthBias(bool bEnable)
    {
        m_EnableDepthBiasStack.top().emplace(bEnable);
        Engine::Instance().GetRenderManager().GetGraphicsContext().SetEnableDepthBias(bEnable);
    }
    
    void RenderState::SetDepthBias(const std::array<float, 3>& depthBias)
    {
        m_DepthBiasStack.top().emplace(depthBias);
        Engine::Instance().GetRenderManager().GetGraphicsContext().SetDepthBias(depthBias);
    }
    
    void RenderState::SetFrontFace(eFrontFace nFrontFace)
    {
        m_FrontFaceStack.top().emplace(nFrontFace);
        Engine::Instance().GetRenderManager().GetGraphicsContext().SetFrontFace(nFrontFace);
    }
    
    void RenderState::SetBlendMode(eBlendMode nBlendMode)
    {
        m_BlendModeStack.top().emplace(nBlendMode);
        Engine::Instance().GetRenderManager().GetGraphicsContext().SetBlendMode(nBlendMode);
    }

    void RenderState::SetPolygonMode(ePolygonMode nPolygonMode)
    {
        m_PolygonModeStack.top().emplace(nPolygonMode);
        Engine::Instance().GetRenderManager().GetGraphicsContext().SetPolygonMode(nPolygonMode);
    }

    Viewport RenderState::GetViewport() const
    {
        auto size = Engine::Instance().GetWindow()->GetSize();
        return GetEffectiveState(m_ViewportStack,
            {0, 0, static_cast<float>(size.x), static_cast<float>(size.y)});
    }

    Rect RenderState::GetScissor() const
    {
        auto size = Engine::Instance().GetWindow()->GetSize();
        return GetEffectiveState(m_ScissorStack, {0, 0, size.x, size.y});
    }

    uint32 RenderState::GetStencilReference() const
    {
        return GetEffectiveState(m_StencilReferenceStack, 0u);
    }

    ePrimitiveType RenderState::GetPrimitiveType() const
    {
        return GetEffectiveState(m_PrimitiveTypeStack, ePrimitiveType::kTriangleList);
    }

    bool RenderState::GetEnableDepthTest() const
    {
        return GetEffectiveState(m_EnableDepthTestStack, false);
    }

    eCullMode RenderState::GetCullMode() const
    {
        return GetEffectiveState(m_CullModeStack, eCullMode::kBack);
    }

    bool RenderState::GetEnableDepthWrites() const
    {
        return GetEffectiveState(m_EnableDepthWriteStack, true);
    }

    eCompareOperation RenderState::GetDepthCompareOp() const
    {
        return GetEffectiveState(m_DepthCompareOpStack,
            Engine::Instance().GetGraphicsEngine().IsReverseZ()
                ? eCompareOperation::kGreater
                : eCompareOperation::kLessEqual);
    }

    bool RenderState::GetEnableStencilTest() const
    {
        return GetEffectiveState(m_EnableStencilTestStack, false);
    }

    std::pair<std::array<eStencilOp, 3>, eCompareOperation> RenderState::GetStencilOp() const
    {
        return GetEffectiveState(m_StencilOpStack, {
            std::array<eStencilOp, 3>{ eStencilOp::kKeep, eStencilOp::kKeep, eStencilOp::kKeep },
            eCompareOperation::kAlways
        });
    }

    bool RenderState::GetEnableDepthBias() const
    {
        return GetEffectiveState(m_EnableDepthBiasStack, false);
    }

    std::array<float, 3> RenderState::GetDepthBias() const
    {
        return GetEffectiveState(m_DepthBiasStack, std::array<float, 3>{ 0.0f, 0.0f, 0.0f });
    }

    eFrontFace RenderState::GetFrontFace() const
    {
        return GetEffectiveState(m_FrontFaceStack, eFrontFace::kCounterClockwise);
    }

    eBlendMode RenderState::GetBlendMode() const
    {
        return GetEffectiveState(m_BlendModeStack, eBlendMode::kOpaque);
    }

    ePolygonMode RenderState::GetPolygonMode() const
    {
        return GetEffectiveState(m_PolygonModeStack, ePolygonMode::kFill);
    }
}
