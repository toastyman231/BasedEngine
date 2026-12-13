#pragma once

namespace based {
    class IGraphicsContext;
    class IGraphicsSystem;
}

namespace based
{
    enum class eTextureFormat : uint8;
    
    enum class eAntiAliasingMode : uint8
    {
        kNone,
        kMSAA2x,
        kMSAA4x,
        kMSAA8x
    };

    struct SwapchainResizeEventInfo
    {
        Vec2 m_v2NewSize;
    };
    
    // The RenderManager is really just for handling ordering and executing render Systems, presentation,
    // and maybe compute dispatches
    class RenderManager final : public NonMoveable
    {
        friend class Engine;
    public:

        static constexpr uint32 kMaxFramesInFlight = 2;

        IGraphicsEngine& GetGraphicsEngine() const
        {
            BASED_ASSERT(m_pGraphicsEngine, "Trying to get graphics engine when one doesn't exist!");
            return *m_pGraphicsEngine;
        }

        eAntiAliasingMode GetAntiAliasingMode() const;

        UUID AddGraphicsSystem(std::unique_ptr<IGraphicsSystem> pSystem);

        template <typename T, typename Func>
        void ConnectSwapchainResizeCallback(T* pObject, Func callback)
        {
            m_swapchainResizeDispatcher.sink<SwapchainResizeEventInfo>().connect(
                pObject,
                [pObject, callback](const SwapchainResizeEventInfo& event)
                {
                    std::invoke(callback, pObject, event);
                }    
            );
        }

        void DisconnectSwapchainResizeCallback(const void* pObject)
        {
            m_swapchainResizeDispatcher.sink<SwapchainResizeEventInfo>().disconnect(pObject);
        }

        void MarkSwapchainDirty()
        {
            m_bSwapchainNeedsUpdate = true;
        }

        IGraphicsContext& GetGraphicsContext() const;
        uint32 GetFrameIndex() const { return m_nCurrentFrameInFlightIndex; }

    private:
        RenderManager() = default;
        ~RenderManager() = default;

        static RenderManager* Create();

        void InitializeGraphicsEngine();

        void BeginRender();
        void Render();
        void EndRender();

        void Shutdown();
        
        entt::dispatcher m_swapchainResizeDispatcher;
        // 0 - Graphics, 1 - Compute, 2 - Transfer (probably unused)
        std::array<std::array<uint64, 3>, kMaxFramesInFlight> m_aFrameCompletion{};
        std::vector<std::unique_ptr<IGraphicsSystem>> m_vGraphicsSystems;
        IGraphicsEngine* m_pGraphicsEngine = nullptr;
        uint32 m_nCurrentFrameInFlightIndex = 0;
        bool m_bSwapchainNeedsUpdate = false;
    };
}
