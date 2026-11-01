#pragma once

#include "GpuBuffer.h"

namespace based
{
    struct Vertex
    {
        Vec3 position;
        Vec3 normal;
        Vec2 uv;
    };

    constexpr size_t kMaxMeshNameLength = 160;

    template <typename VertexType = Vertex, typename IndexType = uint16>
    requires IsIndexType<IndexType>
    class MeshBuilder final : public NonCopyable
    {
        friend class ResourceManager;
    public:

        MeshBuilder& SetName(std::string_view strName)
        {
            if (strName.empty()) return *this;
            
            size_t stLength = strName.copy(m_strName, strName.size());
            m_strName[stLength] = '\0';
            return *this;
        }

        MeshBuilder& SetVertices(const std::vector<VertexType>& vVertices)
        {
            m_vVertices = vVertices;
            return *this;
        }

        MeshBuilder& SetIndices(const std::vector<IndexType>& vIndices)
        {
            m_vIndices = vIndices;
            return *this;
        }

        MeshBuilder& SetPoolToUse(ePoolIdentifier nPoolToUse)
        {
            m_nPoolToUse = nPoolToUse;
            return *this;
        }

        UUID GetUUID() const { return m_nUUID; }
        
    private:
        char m_strName[kMaxMeshNameLength] = "Unnamed Mesh";
        std::vector<VertexType> m_vVertices;
        std::vector<IndexType> m_vIndices;
        UUID m_nUUID;
        ePoolIdentifier m_nPoolToUse = ePoolIdentifier::kPersistentDeviceGraphicsPool;
    };

    template <typename VertexType = Vertex, typename IndexType = uint16>
    requires IsIndexType<IndexType>
    class Mesh final : public NonCopyable
    {
        friend class ResourceManager;
    public:
        static constexpr bool IsResource = true;

        UUID GetUUID() const { return m_nUUID; }

        GpuBuffer<VertexType, eBufferType::kVertexIndex>& GetMesh()
        {
            return m_VertexBuffer;
        }
        
    private:
        Mesh() = default;
        ~Mesh() = default;

        char m_strName[kMaxMeshNameLength];
        GpuBuffer<VertexType, eBufferType::kVertexIndex> m_VertexBuffer;
        GpuBuffer<IndexType, eBufferType::kVertexIndex> m_IndexBuffer;
        UUID m_nUUID;
    };
}
