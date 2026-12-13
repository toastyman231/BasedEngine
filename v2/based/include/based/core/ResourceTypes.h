#pragma once

namespace based
{
    template<class T>
    inline constexpr bool IsRegisteredResource = false;

    // The one place a type becomes a resource.
    class Shader;
    class Texture;
    enum class eBufferType : uint8;
    template<typename T, eBufferType kBufferType> class GpuBuffer;
    struct Vertex;
    template <typename VertexType = Vertex, typename IndexType = uint16> requires IsIndexType<IndexType>
    class Mesh;

    template<> inline constexpr bool IsRegisteredResource<Shader>  = true;
    template<> inline constexpr bool IsRegisteredResource<Texture> = true;
    template<typename T, eBufferType kBufferType>
    inline constexpr bool IsRegisteredResource<GpuBuffer<T, kBufferType>> = true;
    template <typename VertexType = Vertex, typename IndexType = uint16> requires IsIndexType<IndexType>
    inline constexpr bool IsRegisteredResource<Mesh<VertexType, IndexType>> = true;

    template<class T>
    concept Resource = IsRegisteredResource<T>; 
}
