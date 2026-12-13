#pragma once

#include "../core/stdx.h"
#include "../core/Handle.h"
#include "../core/ResourceTable.h"
#include "../Engine.h"
#include "../BasedTypeTraits.h"

namespace based
{
    class Shader;
    class Texture;
    class TextureBuilder;
    struct Vertex;
    template <typename VertexType, typename IndexType> requires IsIndexType<IndexType>
    class Mesh;
    template <typename VertexType, typename IndexType> requires IsIndexType<IndexType>
    class MeshBuilder;
    
    class ResourceManager final : public NonMoveable
    {
        friend class Engine;
        template <Resource T>
        friend class Handle;
    public:

        Handle<Texture> CreateTexture(TextureBuilder& builder);

        Handle<Texture> FindTextureByUUID(UUID nUUID);

        template <typename VertexType = Vertex, typename IndexType = uint16>
        requires IsIndexType<IndexType>
        Handle<Mesh<VertexType, IndexType>> CreateEmptyMesh()
        {
            Mesh<VertexType, IndexType>* pMesh = new Mesh<VertexType, IndexType>();
            return GetResourceTableFor<Mesh<VertexType, IndexType>>().InsertResource(pMesh);
        }

        template <typename VertexType = Vertex, typename IndexType = uint16>
        requires IsIndexType<IndexType>
        Handle<Mesh<VertexType, IndexType>> CreateMesh(MeshBuilder<VertexType, IndexType>& builder)
        {
            Mesh<VertexType, IndexType>* pMesh = new Mesh<VertexType, IndexType>();
            strncpy(pMesh->m_strName, builder.m_strName, sizeof(pMesh->m_strName) - 1);
            pMesh->m_strName[sizeof(pMesh->m_strName) - 1] = '\0';

            builder.m_nUUID = pMesh->GetUUID();

            {
                AllocatorScope ac(g_pCurrentMemoryPool, builder.m_nPoolToUse);

                pMesh->m_VertexBuffer.Create(pMesh->m_strName, builder.m_vVertices.size(), builder.m_vVertices);

                pMesh->m_IndexBuffer.Create(pMesh->m_strName, builder.m_vIndices.size(), builder.m_vIndices);
            }
            
            return GetResourceTableFor<Mesh<VertexType, IndexType>>().InsertResource(pMesh);
        }

        Handle<Shader> LoadShader(std::string_view strPath);

    private:
        ResourceManager() = default;
        ~ResourceManager() = default;

        static ResourceManager* Create();

        void Shutdown();
        
        static size_t GetNextTypeID()
        {
            static std::atomic<size_t> nCounter = 0;
            return nCounter.fetch_add(1, std::memory_order_relaxed);
        }

        template <typename T> requires Resource<T>
        ResourceTable<T>& GetResourceTableFor()
        {
            // ID is calculated once per type T, so we don't have to pay the cost of type erasure
            static const size_t stTypeID = GetNextTypeID();
            AllocatorScope ac(ePoolIdentifier::kPersistentPool); // Make sure the ResourceTable itself goes into the persistent pool

            {
                std::shared_lock readLock(m_tablesMutex);
                if (stTypeID < m_vResourceTables.size() && m_vResourceTables[stTypeID])
                {
                    return static_cast<ResourceTable<T>&>(*m_vResourceTables[stTypeID]);
                }
            }

            std::scoped_lock writeLock(m_tablesMutex);
            if (stTypeID >= m_vResourceTables.size())
            {
                m_vResourceTables.resize(stTypeID + 1);
            }
            if (!m_vResourceTables[stTypeID])
            {
                // make_unique can't call ResourceTable's private constructor, but ResourceManager can
                m_vResourceTables[stTypeID] = std::unique_ptr<ResourceTable<T>>(new ResourceTable<T>());
            }

            return static_cast<ResourceTable<T>&>(*m_vResourceTables[stTypeID]);
        }

        std_p::vector<std::unique_ptr<IResourceTable>> m_vResourceTables;
        mutable std::shared_mutex m_tablesMutex;
    };

    template <Resource ResourceType>
    bool Handle<ResourceType>::IsValid() const noexcept
    {
        bool bNotNull = *this != Null();
        bool bValidIndex = m_nIndex != kInvalidIndex;
        bool bOccupied = false;
        bool bValidGeneration = false;
        bool bValidPointer = false;

        if (bNotNull && bValidIndex)
        {
            ResourceSlot<ResourceType>& slot = Engine::Instance().GetResourceManager()
                                                                 .GetResourceTableFor<ResourceType>()
                                                                 .m_vResourceSlots[m_nIndex];
            bOccupied = slot.m_bOccupied;
            bValidGeneration = slot.m_nGeneration == m_nGeneration;
            bValidPointer = slot.m_pResource;
        }
            
        return bNotNull && bValidIndex && bOccupied && bValidGeneration && bValidPointer;
    }

    template <Resource ResourceType>
    ResourceType* Handle<ResourceType>::Get()
    {
        if (!IsValid()) return nullptr;
        return Engine::Instance().GetResourceManager()
                    .GetResourceTableFor<ResourceType>()
                    .m_vResourceSlots[m_nIndex].m_pResource;
    }

    template <Resource ResourceType>
    const ResourceType* Handle<ResourceType>::Get() const
    {
        if (!IsValid()) return nullptr;
        return Engine::Instance().GetResourceManager()
                    .GetResourceTableFor<ResourceType>()
                    .m_vResourceSlots[m_nIndex].m_pResource;
    }

    template <Resource ResourceType>
    void Handle<ResourceType>::AddRef()
    {
        if (m_nIndex != kInvalidIndex) return;
        ++Engine::Instance().GetResourceManager()
                            .GetResourceTableFor<ResourceType>()
                                .m_vResourceSlots[m_nIndex].m_nReferences;
    }

    template <Resource ResourceType>
    void Handle<ResourceType>::UnRef()
    {
        if (m_nIndex != kInvalidIndex) return;
        --Engine::Instance().GetResourceManager()
                            .GetResourceTableFor<ResourceType>()
                                .m_vResourceSlots[m_nIndex].m_nReferences;
    }
}
