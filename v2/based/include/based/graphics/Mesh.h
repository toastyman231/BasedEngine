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

    template <typename VertexType = Vertex>
    class Mesh final : public NonCopyable
    {
    public:
        
    private:
        Mesh() = default;
        ~Mesh() = default;

        GpuBuffer<VertexType, eBufferType::kVertexIndex> m_VertexBuffer;
    };
}
