#pragma once
#include "core/EngineSystem.h"
#include "GraphicsPlatformImpl.h"

namespace based
{
    class IGraphicsSystem
    {
    public:

        virtual ~IGraphicsSystem() = default;
        
        virtual void BeginRender() = 0;
        virtual void Render() = 0;
        virtual void EndRender() = 0;

        UUID GetUUID() const { return m_UUID; }

    protected:
        IGraphicsSystem() = default;

    private:
        UUID m_UUID;
    };
    
    class IRenderSystem : public IEngineSystem, public IGraphicsSystem
    {
    public:
        virtual void Initialize();

        void Update(float fDeltaTime) override {}

        void BeginRender() override;
        void Render() override = 0;
        void EndRender() override;

        virtual void SetupAttachments() = 0;

    protected:
        IRenderSystem() : IEngineSystem() {}
        ~IRenderSystem() override = default;

        RenderTarget m_RenderTarget;
    };

    // A compute system is mostly the same as a render system,
    // it just doesn't have the overhead of tracking a bunch of render targets
    // and has different pipeline setup (you can still dispatch compute shaders in a render system tho)
    class IComputeSystem : public IEngineSystem, public IGraphicsSystem
    {
    public:

        void Update(float fDeltaTime) override {}

        void BeginRender() override = 0;
        void Render() override = 0;
        void EndRender() override = 0;
    
    protected:
        IComputeSystem() : IEngineSystem() {}
        ~IComputeSystem() override = default;
    };

    class MainSceneRenderSystem final : public IRenderSystem
    {
        friend class RenderManager;
    public:
        static std::unique_ptr<MainSceneRenderSystem> CreateSystem();
        
        ~MainSceneRenderSystem() override = default;

        void SetupAttachments() override;
        
        void Render() override;

    private:
        MainSceneRenderSystem() = default;
    };
}
