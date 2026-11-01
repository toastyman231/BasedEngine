#pragma once
#include "RenderTarget.h"
#include "core/EngineSystem.h"

namespace based
{
    class IGraphicsSystem
    {
    public:
        static constexpr size_t kMaxAttachments = 9; // 8 Color + 1 Depth/Stencil (fine for now, might have to raise this for MSAA)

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

    template <size_t N>
    concept ValidAttachmentCount = N <= IGraphicsSystem::kMaxAttachments;
    
    class IRenderSystem : public IEngineSystem, public IGraphicsSystem
    {
        template <size_t N> 
        requires ValidAttachmentCount<N>
        friend class IRenderSystemConfig;
    public:
        virtual void Initialize();

        void Update(float fDeltaTime) override {}

        void BeginRender() override;
        void Render() override = 0;
        void EndRender() override = 0;

    private:
        IRenderSystem() : IEngineSystem() {}
        ~IRenderSystem() override = default;

        // Fill in the m_Attachments array, so that the base BeginRender implementation
        // can be used for most simple render systems
        virtual void SetupAttachments() = 0;
    };

    // IRenderSystem is split into two classes like this for portability reasons. Having the API class be
    // templated won't always instantiate the same way on all compilers, and it makes it hard to hide
    // implementations in the source file. So we template the Config class below and derive from that.
    // Since the API classes constructor is private, we can't directly instantiate from it (which is what we want).

    // Default number of attachments is 2 (1 color, 1 depth/stencil)
    template <size_t kNumAttachments = 2> requires ValidAttachmentCount<kNumAttachments>
    class IRenderSystemConfig : public IRenderSystem
    {
    protected:
        std::array<RenderTarget, kNumAttachments> m_Attachments;
    };

    // A compute system is mostly the same as a render system,
    // it just doesn't have the overhead of tracking a bunch of render targets
    // and doesn't need to do any pipeline setup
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

    class MainSceneRenderSystem final : public IRenderSystemConfig<>
    {
        friend class RenderManager;
    public:
        static std::unique_ptr<MainSceneRenderSystem> CreateSystem();
        
        ~MainSceneRenderSystem() override = default;
        
        void Render() override;
        void EndRender() override;

    private:
        MainSceneRenderSystem() = default;
        
        void SetupAttachments() override;
    };
}
