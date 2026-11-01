#include "pch.h"
#include "graphics/GraphicsEngine.h"
#include "graphics/RenderManager.h"

#include "graphics/PlatformGraphicsContext.h"
#include "graphics/RenderSystem.h"
#include "memory/MemoryPoolHeader.h"

namespace based
{
    static thread_local PlatformGraphicsContext s_ThreadGraphicsContexts[RenderManager::kFramesInFlight];
    
    RenderManager* RenderManager::Create()
    {
        static bool bDoOnce = false;
        BASED_ASSERT(!bDoOnce, "Trying to create a second RenderManager is not allowed! Get it from the Engine!");

        AllocatorScope ac(ePoolIdentifier::kPersistentPool);
        RenderManager* pRenderManager = new RenderManager();
        BASED_ASSERT(pRenderManager, "Something went wrong trying to create RenderManager!");
        if (pRenderManager)
        {
            bDoOnce = true;
            return pRenderManager;
        }

        return nullptr;
    }

    void RenderManager::InitializeGraphicsEngine()
    {
        m_pGraphicsEngine = dynamic_cast<IGraphicsEngine*>(new PlatformGraphicsEngine());
        BASED_ASSERT(m_pGraphicsEngine, "Error creating platform graphics engine!");
        if (m_pGraphicsEngine)
        {
            m_pGraphicsEngine->Initialize();
        }
    }

    eAntiAliasingMode RenderManager::GetAntiAliasingMode() const
    {
        // TODO: Enable MSAA. For now this will just statically return kNone
        return eAntiAliasingMode::kNone;
    }

    // Returns the system's UUID in case we need to find it in the future
    // There probably won't be too many systems, so we can just iterate until we find the matching UUID for now.
    // And in the future we can always convert to an unordered_map keyed by UUID if the search is a bottleneck
    UUID RenderManager::AddGraphicsSystem(std::unique_ptr<IGraphicsSystem> pSystem)
    {
        BASED_ASSERT(pSystem, "Don't pass a null system pointer to AddGraphicsSystem!");
        if (!pSystem) return g_InvalidUUID;

        AllocatorScope ac(ePoolIdentifier::kPersistentPool);
        m_vGraphicsSystems.emplace_back(std::move(pSystem));

        // TODO: Update Render Graph

        return m_vGraphicsSystems.back()->GetUUID();
    }

    IGraphicsContext& RenderManager::GetGraphicsContext() const
    {
        return s_ThreadGraphicsContexts[m_nCurrentFrameInFlightIndex];
    }

    void RenderManager::Shutdown()
    {
        AllocatorScope ac(ePoolIdentifier::kPersistentPool);
        BASED_ASSERT(m_pGraphicsEngine, "Invalid graphics engine! Has it been destroyed already?");
        if (m_pGraphicsEngine)
        {
            m_pGraphicsEngine->Shutdown();
        }
    }
}
