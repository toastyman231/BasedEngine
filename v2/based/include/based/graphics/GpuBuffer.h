#pragma once
#include "PlatformGpuBuffer.h"

namespace based
{
    template <typename T, eBufferType kBufferType>
    class GpuBuffer : public IGpuBuffer
    {
    public:
        static constexpr size_t kMaxNameLength = 32;

        GpuBuffer() : IGpuBuffer()
        {
            m_eBufferType = kBufferType;
        }
        ~GpuBuffer() override = default;
        
        bool Create(const char* pName, size_t nNumElements, std::optional<std::span<T>> maybeInitialData = std::nullopt)
        {
            const bool bHasInitialData = maybeInitialData.has_value();
            return Create(pName, nNumElements, sizeof(T), m_eBufferType,
                bHasInitialData ? static_cast<void*>(maybeInitialData.value().data()) : nullptr);
        }
        
        void Destroy() override
        {
            m_PlatformBuffer.Destroy();
            m_bCreated = false;
        }

        // Prefer calling GetMappedView
        ScopedMapping GetMapping(eBufferAccess nBufferAccess) override
        {
            return m_PlatformBuffer.GetMapping(nBufferAccess);
        }

        ScopedMapping::View<T> GetMappedView(eBufferAccess nBufferAccess)
        {
            return m_PlatformBuffer.GetMapping(nBufferAccess).As<T>();
        }

    private:
        
        bool Create(const char* pName, size_t nNumElements, size_t stElementSize, eBufferType eBufferType,
            void* pInitialData) override
        {
            if (m_bCreated)
            {
                Destroy();
            }

            if (pName)
            {
                strncpy(m_strName, pName, kMaxNameLength - 1);
                m_strName[kMaxNameLength - 1] = '\0';
            }

            // We set these so that the internal state is correct if we need to Map e.g.
            m_nNumElements = nNumElements;
            m_stElementSize = stElementSize;
            m_bCreated = true;

            const bool bReturn = m_PlatformBuffer.Create(pName, nNumElements, stElementSize, m_eBufferType, pInitialData);
            if (!bReturn)
            {
                m_bCreated = false;
                return false;
            }

            return true;
        }
        
        bool SetRaw(void* pData, size_t nNumElements, size_t stElementSize, eBufferType eBufferType) override
        {
            BASED_ASSERT(m_bCreated, "Don't call Set on a buffer that hasn't been initialized!");
            if (!m_bCreated) return false;

            if (nNumElements == m_PlatformBuffer.m_nNumElements && stElementSize == m_PlatformBuffer.m_stElementSize)
            {
                return m_PlatformBuffer.SetRaw(pData, nNumElements, stElementSize, eBufferType);
            }

            return Create(&m_strName[0], nNumElements, stElementSize, eBufferType, pData);
        }

        uint8* Map(eBufferAccess nBufferAccess) override
        {
            BASED_ASSERT(m_bCreated, "Don't call Map on a buffer that hasn't been initialized!");
            if (!m_bCreated) return nullptr;
            return m_PlatformBuffer.Map(nBufferAccess);
        }
        
        bool Unmap() override
        {
            BASED_ASSERT(m_bCreated, "Don't call Unmap on a buffer that hasn't been initialized!");
            if (!m_bCreated) return false;
            return m_PlatformBuffer.Unmap();
        }
        
        char m_strName[kMaxNameLength] = "Default Buffer";
        PlatformGpuBuffer m_PlatformBuffer;
    };
}
