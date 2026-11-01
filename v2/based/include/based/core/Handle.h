#pragma once

#include "../BasedTypeTraits.h"
#include "../Engine.h"
#include "../memory/ResourceManager.h"

namespace based
{
    template <typename ResourceType> requires Resource<ResourceType>
    class Handle final
    {
        friend class ResourceManager;
        template <typename T> requires Resource<T>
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

        bool IsValid() const noexcept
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

        ResourceType* Get()
        {
            if (!IsValid()) return nullptr;
            return Engine::Instance().GetResourceManager()
                        .GetResourceTableFor<ResourceType>()
                        .m_vResourceSlots[m_nIndex].m_pResource;
        }

        const ResourceType* Get() const
        {
            if (!IsValid()) return nullptr;
            return Engine::Instance().GetResourceManager()
                        .GetResourceTableFor<ResourceType>()
                        .m_vResourceSlots[m_nIndex].m_pResource;
        }

        static constexpr Handle Null() noexcept { return {}; }

    private:
        static constexpr uint32 kInvalidIndex = std::numeric_limits<uint32>::max();
        
        Handle(uint32 nIndex, uint32 nGeneration)
            : m_nIndex(nIndex), m_nGeneration(nGeneration)
        {
            AddRef();
        }

        void AddRef()
        {
            if (m_nIndex != kInvalidIndex) return;
            ++Engine::Instance().GetResourceManager()
                                .GetResourceTableFor<ResourceType>()
                                    .m_vResourceSlots[m_nIndex].m_nReferences;
        }
        
        void UnRef()
        {
            if (m_nIndex != kInvalidIndex) return;
            --Engine::Instance().GetResourceManager()
                                .GetResourceTableFor<ResourceType>()
                                    .m_vResourceSlots[m_nIndex].m_nReferences;
        }
        
        uint32 m_nIndex = kInvalidIndex;
        uint32 m_nGeneration = 0;
    };
}
