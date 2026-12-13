#pragma once

#include "IGpuBuffer.h"
#include "GraphicsPlatformImpl.h"

namespace based
{
    template<class B>
    concept GpuBufferBackend = std::derived_from<B, IGpuBuffer> && std::is_final_v<B>;

    static_assert(GpuBufferBackend<PlatformGpuBuffer>, "Platform backend must derive from IGpuBuffer and be final");
    
    template <typename T, eBufferType kBufferType>
    class GpuBuffer final : public NonCopyable
    {
    public:
        
        GpuBuffer()
            : m_PlatformBuffer()
        {
            m_PlatformBuffer.m_eBufferType = kBufferType;
        }
        ~GpuBuffer() = default;
        
        bool Create(const char* pName, size_t nNumElements, std::optional<std::span<T>> maybeInitialData = std::nullopt)
        {
            const bool bHasInitialData = maybeInitialData.has_value();
            const bool bResult = m_PlatformBuffer.OnCreate(pName, nNumElements, sizeof(T), m_PlatformBuffer.m_eBufferType,
                bHasInitialData ? static_cast<void*>(maybeInitialData.value().data()) : nullptr);

            if (!bResult)
            {
                m_PlatformBuffer.m_nNumElements = 0;
                m_PlatformBuffer.m_stElementSize = 0;
                m_PlatformBuffer.m_bCreated = false;
            }

            return bResult;
        }
        
        void Destroy()
        {
            m_PlatformBuffer.Destroy();
        }

        uint8* Map(eBufferAccess nBufferAccess)
        {
            return m_PlatformBuffer.OnMap(nBufferAccess);
        }

        bool Unmap()
        {
            return m_PlatformBuffer.OnUnmap();
        }

        // Do not do something like buffer.GetMapping().As<X>(), this will cause a premature Unmapping due to the
        // temporary returned by GetMapping being destroyed. Always do a two-line initialization.
        IGpuBuffer::ScopedMapping GetMapping(eBufferAccess nBufferAccess)
        {
            return m_PlatformBuffer.GetMapping(nBufferAccess);
        }

    private:
        
        PlatformGpuBuffer m_PlatformBuffer;
    };
}
