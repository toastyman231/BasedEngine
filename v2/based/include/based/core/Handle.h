#pragma once

#include "../core/ResourceTypes.h"
#include "../BasedTypeTraits.h"

namespace based
{
    template <Resource ResourceType>
    class Handle final
    {
        friend class ResourceManager;
        template <typename T> requires ResourceContract<T>
        friend class ResourceTable;
    public:
        // Constructors
        Handle() = default;
        
        Handle(const Handle& other)
        {
            m_nIndex = other.m_nIndex;
            m_nGeneration = other.m_nGeneration;
            if (m_nIndex != kInvalidIndex) AddRef();
        }
        Handle(Handle&& other) noexcept
        {
            m_nIndex = other.m_nIndex;
            m_nGeneration = other.m_nGeneration;
            if (m_nIndex != kInvalidIndex) AddRef();
        }
        
        ~Handle() { if (m_nIndex != kInvalidIndex) UnRef(); }

        // Operators

        Handle& operator=(const Handle& other)
        {
            m_nIndex = other.m_nIndex;
            m_nGeneration = other.m_nGeneration;
            AddRef();

            return *this;
        }
        Handle& operator=(Handle&& other) noexcept
        {
            m_nIndex = other.m_nIndex;
            m_nGeneration = other.m_nGeneration;
            AddRef();

            return *this;
        }
        
        ResourceType* operator ->() noexcept
        {
            return Get();
        }

        const ResourceType* operator->() const noexcept
        {
            return Get();
        }

        ResourceType& operator*() noexcept
        {
            return *Get();
        }

        const ResourceType& operator*() const noexcept
        {
            return *Get();
        }

        friend bool operator==(const Handle& lhs, const Handle& rhs) noexcept
        {
            return lhs.m_nIndex == rhs.m_nIndex && lhs.m_nGeneration == rhs.m_nGeneration;
        }

        friend bool operator!=(const Handle& lhs, const Handle& rhs) noexcept
        {
            return !(lhs == rhs);
        }

        constexpr explicit operator bool() const noexcept
        {
            return IsValid();
        }

        // These 3 are defined in ResourceManager.h since they depend on it's types
        bool IsValid() const noexcept;
        ResourceType* Get();
        const ResourceType* Get() const;

        static constexpr Handle Null() noexcept { return {}; }

    private:
        static constexpr uint32 kInvalidIndex = std::numeric_limits<uint32>::max();
        
        Handle(uint32 nIndex, uint32 nGeneration)
            : m_nIndex(nIndex), m_nGeneration(nGeneration)
        {
            AddRef();
        }

        // Also defined in ResourceManager.h
        void AddRef();
        void UnRef();
        
        uint32 m_nIndex = kInvalidIndex;
        uint32 m_nGeneration = 0;
    };
}
