#include "pch.h"
#include "graphics/RenderSystem.h"

#include "core/Window.h"
#include "graphics/vulkan/VulkanGraphicsEngine.h"

namespace based
{
    void MainSceneRenderSystem::SetupAttachments()
    {
        auto& GE = GetVulkanEngine(Engine::Instance().GetGraphicsEngine());
        auto& ResourceMan = Engine::Instance().GetResourceManager();

        TextureBuilder builder{};
        builder.SetName("SceneDepth");
        builder.SetFormat(GE.GetDepthFormat());
        // TODO: Use render resolution from settings, and make sure it updates when the user changes it
        IVec2 v2WindowSize = Engine::Instance().GetWindow()->GetSize();
        builder.SetSize(v2WindowSize.x, v2WindowSize.y);
        builder.SetFlags(eTextureFlags::kRenderTarget | eTextureFlags::kDepthStencil);

        Handle<Texture> hDepthTex = ResourceMan.CreateTexture(builder);
        BASED_ASSERT(hDepthTex, "Something went wrong creating Main Scene Depth Texture!");

        // Passing a null handle means we want to use the latest swapchain image
        m_Attachments[0].CreateFrom(Handle<Texture>::Null());
        m_Attachments[1].CreateFrom(hDepthTex);
    }

    void IRenderSystem::Initialize()
    {
        SetupAttachments();
    }

    void IRenderSystem::BeginRender()
    {
        // TODO: Setup rendering and stuff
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

    void MainSceneRenderSystem::Render()
    {
        // TODO: Render the scene! (when we have one)
    }

    void MainSceneRenderSystem::EndRender()
    {
        // TODO: Clean up
    }
}
