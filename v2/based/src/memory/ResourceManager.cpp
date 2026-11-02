#include "pch.h"
#include "memory/ResourceManager.h"

#include "core/Defer.h"
#include "core/FileSystem.h"
#include "core/Handle.h"
#include "graphics/Texture.h"
#include "graphics/GraphicsPlatformDefines.h"
#include "memory/MemoryPoolHeader.h"

namespace based
{
    Handle<Texture> ResourceManager::CreateTexture(TextureBuilder& builder)
    {
        AllocatorScope ac(ePoolIdentifier::kTextureCPUPool, builder.m_ePoolToUse);
        
        Texture* pTex = new Texture();
        strncpy(pTex->m_strName, builder.m_strName, sizeof(pTex->m_strName) - 1);
        pTex->m_strName[sizeof(pTex->m_strName) - 1] = '\0';

        // Correct depth based on texture type
        switch (builder.m_eTextureType)
        {
        case eTextureType::k1D:
        case eTextureType::k2D:
        case eTextureType::kCube:
        case eTextureType::k1DArray:
        case eTextureType::k2DArray:
        case eTextureType::kCubeArray:
            builder.m_nDepth = 1;
            break;
        case eTextureType::k3D:
            break;
        case eTextureType::kCount:
            BASED_ASSERT(false, "You shouldn't be passing kCount in as a value!");
            break;
        }

        // Ensure layers are correct as well
        switch (builder.m_eTextureType)
        {
        case eTextureType::k1D:
        case eTextureType::k2D:
        case eTextureType::k3D:
            builder.m_nLayers = 1;
            break;
        case eTextureType::k1DArray:
        case eTextureType::k2DArray:
            break;
        case eTextureType::kCubeArray:
            builder.m_nLayers = builder.m_nLayers * 6;
            break;
        case eTextureType::kCube:
            builder.m_nLayers = 6;
            break;
        case eTextureType::kCount:
            BASED_ASSERT(false, "You shouldn't be passing kCount in as a value!");
            break;
        }

        pTex->m_nWidth = builder.m_nWidth;
        pTex->m_nHeight = builder.m_nHeight;
        pTex->m_nDepth = builder.m_nDepth;
        pTex->m_nLayers = builder.m_nLayers;
        pTex->m_nNumMips = builder.m_nNumMips;
        pTex->m_nFlags = builder.m_nFlags;
        pTex->m_eTextureType = builder.m_eTextureType;
        pTex->m_eFormat = builder.m_eFormat;

        // So the system texture can look up an existing allocation (for aliases, etc.)
        builder.m_nUUID = pTex->m_nResourceID;

        pTex->m_pSystemTexture = SystemTexture::AllocateSystemTexture(builder);

        return GetResourceTableFor<Texture>().InsertResource(pTex);
    }

    Handle<Texture> ResourceManager::FindTextureByUUID(UUID nUUID)
    {
        std::scoped_lock lock(m_tablesMutex);
        
        auto& slots = GetResourceTableFor<Texture>().m_vResourceSlots;
        auto it = std::ranges::find_if(slots,
            [nUUID](const ResourceSlot<Texture>& slot)
            {
                return slot.m_pResource && slot.m_pResource->GetUUID() == nUUID;
            });
        if (it != slots.end())
        {
            return Handle<Texture>(std::distance(slots.begin(), it), it->m_nGeneration);
        }

        return Handle<Texture>::Null();
    }

    Handle<Shader> ResourceManager::LoadShader(std::string_view strPath)
    {
        Shader* pShader = new Shader(strPath);
        bool bNeedsCleanup = false;
        DEFER {
            if (bNeedsCleanup) delete pShader;
        };
        
        vfspp::IFilePtr pFile = FileSystem().OpenFile(pShader->GetPathString(), vfspp::IFile::FileMode::Read);
        BASED_ASSERT_FMT(pFile, "Error opening file {}!", strPath);
        if (!pFile)
        {
            bNeedsCleanup = true;
            return Handle<Shader>::Null();
        }

        std::vector<uint8> vBuffer(pFile->Size());
        pFile->Read(vBuffer);
        pFile->Close();

        pShader->Initialize(vBuffer);
        
        return GetResourceTableFor<Shader>().InsertResource(pShader);
    }

    ResourceManager* ResourceManager::Create()
    {
        static bool bDoOnce = false;
        BASED_ASSERT(!bDoOnce, "Trying to create a second RenderManager is not allowed! Get it from the Engine!");

        AllocatorScope ac(ePoolIdentifier::kPersistentPool);
        ResourceManager* pResourceManager = new ResourceManager();
        BASED_ASSERT(pResourceManager, "Something went wrong trying to create ResourceManager!");
        if (pResourceManager)
        {
            bDoOnce = true;
            return pResourceManager;
        }

        return nullptr;
    }

    void ResourceManager::Shutdown()
    {
        // Nothing to do here for now
    }
}
