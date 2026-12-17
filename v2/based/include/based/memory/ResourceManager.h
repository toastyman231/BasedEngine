#pragma once

#include "../core/stdx.h"
#include "../core/Handle.h"
#include "../core/ResourceTable.h"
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
            return m_ResourceTableStore.GetResourceTableFor<Mesh<VertexType, IndexType>>().InsertResource(pMesh);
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
            
            return m_ResourceTableStore.GetResourceTableFor<Mesh<VertexType, IndexType>>().InsertResource(pMesh);
        }

        Handle<Shader> LoadShader(std::string_view strPath);

    private:
        ResourceManager() {}
        ~ResourceManager() = default;

        static ResourceManager* Create();

        void Shutdown();

        ResourceTableStore m_ResourceTableStore;
    };
}
