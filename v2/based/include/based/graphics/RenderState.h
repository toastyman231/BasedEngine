#pragma once
#include "Pipeline.h"
#include "../core/stdx.h"

namespace based
{
    class RenderState final : public NonCopyable
    {
        template <typename T>
        using RenderStateStack = std_a::stack<std::optional<T>>;
        // TODO: These use the scratch pool, which still needs to get automatically cleared
    public:
        
        void PushInitialState();
        void PushMarker();
        void PopToMarker();
        void Clear();

        void SetViewport(const Viewport& viewport);
        void SetScissor(const Rect& scissor);
        void SetStencilReference(uint32 nRef);
        void SetPrimitiveType(ePrimitiveType nPrimitiveType);
        void SetEnableDepthTest(bool bEnable);
        void SetCullMode(eCullMode nCullMode);
        void SetEnableDepthWrites(bool bEnable);
        void SetDepthCompareOp(eCompareOperation nCompareOp);
        void SetEnableStencilTest(bool bEnable);
        void SetStencilOp(const std::pair<std::array<eStencilOp, 3>, eCompareOperation>& stencilOp);
        void SetEnableDepthBias(bool bEnable);
        void SetDepthBias(const std::array<float, 3>& depthBias);
        void SetFrontFace(eFrontFace nFrontFace);
        void SetBlendMode(eBlendMode nBlendMode);
        void SetPolygonMode(ePolygonMode nPolygonMode);
        
        Viewport GetViewport() const;
        Rect GetScissor() const;
        uint32 GetStencilReference() const;
        ePrimitiveType GetPrimitiveType() const;
        bool GetEnableDepthTest() const;
        eCullMode GetCullMode() const;
        bool GetEnableDepthWrites() const;
        eCompareOperation GetDepthCompareOp() const;
        bool GetEnableStencilTest() const;
        std::pair<std::array<eStencilOp, 3>, eCompareOperation> GetStencilOp() const;
        bool GetEnableDepthBias() const;
        std::array<float, 3> GetDepthBias() const;
        eFrontFace GetFrontFace() const;
        eBlendMode GetBlendMode() const;
        ePolygonMode GetPolygonMode() const;
    
    private:

        template <typename T>
        void PopToMarkerHelper(RenderStateStack<T>& stack, size_t marker)
        {
            while (!stack.empty() && stack.size() > marker)
            {
                stack.pop();
            }
        }

        template <typename T>
        static T GetEffectiveState(const RenderStateStack<T>& stack, const T& defaultValue)
        {
            // Access the underlying container 'c' of std_a::stack without copying/popping
            struct StackAccessor : RenderStateStack<T>
            {
                static const auto& GetContainer(const RenderStateStack<T>& s)
                {
                    return static_cast<const StackAccessor&>(s).c;
                }
            };

            const auto& container = StackAccessor::GetContainer(stack);
            for (auto it = container.rbegin(); it != container.rend(); ++it)
            {
                if (it->has_value())
                {
                    return **it;
                }
            }

            return defaultValue;
        }
        
        RenderStateStack<Viewport> m_ViewportStack;
        RenderStateStack<Rect> m_ScissorStack;
        RenderStateStack<uint32> m_StencilReferenceStack;
        RenderStateStack<ePrimitiveType> m_PrimitiveTypeStack;
        RenderStateStack<bool> m_EnableDepthTestStack;
        RenderStateStack<eCullMode> m_CullModeStack;
        RenderStateStack<bool> m_EnableDepthWriteStack;
        RenderStateStack<eCompareOperation> m_DepthCompareOpStack;
        RenderStateStack<bool> m_EnableStencilTestStack;
        RenderStateStack<std::pair<std::array<eStencilOp, 3>, eCompareOperation>> m_StencilOpStack;
        RenderStateStack<bool> m_EnableDepthBiasStack;
        RenderStateStack<std::array<float, 3>> m_DepthBiasStack;
        RenderStateStack<eFrontFace> m_FrontFaceStack;
        RenderStateStack<eBlendMode> m_BlendModeStack;
        RenderStateStack<ePolygonMode> m_PolygonModeStack;

        enum eIndices : uint8
        {
            kViewportIndex,
            kScissorIndex,
            kStencilRefIndex,
            kPrimTypeIndex,
            kEnableDepthTestIndex,
            kCullModeIndex,
            kEnableDepthWriteIndex,
            kDepthCompareIndex,
            kEnableStencilIndex,
            kStencilOpIndex,
            kEnableDepthBiasIndex,
            kDepthBiasIndex,
            kFrontFaceIndex,
            kBlendModeIndex,
            kPolygonModeIndex
        };
        
        static constexpr size_t kNumStates = enchantum::count<eIndices>;
        
        RenderStateStack<std::array<size_t, kNumStates>> m_MarkerStack;
    };
}
