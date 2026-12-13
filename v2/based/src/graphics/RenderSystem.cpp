#include "pch.h"
#include "graphics/RenderSystem.h"

#include "Engine.h"
#include "core/Window.h"
#include "graphics/vulkan/VulkanGraphicsEngine.h"
#include "memory/ResourceManager.h"

namespace based
{
    void IRenderSystem::Initialize()
    {
        SetupAttachments();
    }

    void IRenderSystem::BeginRender()
    {
        auto& GC = Engine::Instance().GetRenderManager().GetGraphicsContext();
        if (!GC.IsInitialized()) GC.Initialize();
        GC.BeginRender();

        m_RenderTarget.BeginRender();
    }

    void IRenderSystem::EndRender()
    {
        m_RenderTarget.EndRender();

        auto& GC = Engine::Instance().GetRenderManager().GetGraphicsContext();
        GC.EndRender();
    }

    std::unique_ptr<MainSceneRenderSystem> MainSceneRenderSystem::CreateSystem()
    {
        AllocatorScope ac(ePoolIdentifier::kPersistentPool);

        auto pSystem = std::unique_ptr<MainSceneRenderSystem>(new MainSceneRenderSystem());
        BASED_ASSERT(pSystem, "Something went wrong creating the Main Scene Render System!");
        if (!pSystem) return nullptr;
        
        pSystem->Initialize();
        return pSystem;
    }

    void MainSceneRenderSystem::SetupAttachments()
    {
        auto& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());
        auto& ResourceMan = Engine::Instance().GetResourceManager();

        // TODO: Use render resolution from settings, and make sure it updates when the user changes it
        IVec2 v2WindowSize = Engine::Instance().GetWindow()->GetSize();
        
        {
            TextureBuilder builder{};
            builder.SetName("MainScene");
            builder.SetFormat(GE.GetRenderTargetFormat());
            builder.SetSize(v2WindowSize.x, v2WindowSize.y);
            builder.SetFlags(eTextureFlags::kRenderTarget);

            Handle<Texture> hDepthTex = ResourceMan.CreateTexture(builder);
            BASED_ASSERT(hDepthTex, "Something went wrong creating Main Scene Texture!");

            m_RenderTarget.AddAttachment(hDepthTex);
        }
        
        {
            TextureBuilder builder{};
            builder.SetName("SceneDepth");
            builder.SetFormat(GE.GetDepthFormat());
            builder.SetSize(v2WindowSize.x, v2WindowSize.y);
            builder.SetFlags(eTextureFlags::kRenderTarget
                | (GE.IsCombinedDepthStencilFormat() ? eTextureFlags::kDepthStencil : eTextureFlags::kDepthOnly));
            // TODO: Need to figure out what to do when depth and stencil are separate
            BASED_ASSERT(GE.IsCombinedDepthStencilFormat(), "Figure out separate depth/stencil then remove this!");

            Handle<Texture> hDepthTex = ResourceMan.CreateTexture(builder);
            BASED_ASSERT(hDepthTex, "Something went wrong creating Main Scene Depth Texture!");

            m_RenderTarget.AddDepthStencilAttachment(hDepthTex);
        }
    }

    void MainSceneRenderSystem::Render()
    {
        // TODO: Render the scene! (when we have one)
    }
}
