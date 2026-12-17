#pragma once
#include "ResourceTypes.h"
#include "stdx.h"

namespace based
{
    template <Resource ResourceType> class Handle;
    
    template <typename T> requires ResourceContract<T>
    struct ResourceSlot final
    {
        T* m_pResource;
        uint32 m_nReferences; // We reference count the resource, but this is just for tracking, not memory management
        uint32 m_nGeneration; // Does this slot still point to the same resource as some handle?
        bool m_bOccupied;     // Does this slot have anything in it at all?
    };

    // Just so we can track all resource tables in one list
    class IResourceTable : public NonCopyable
    {
    public:
        virtual ~IResourceTable() = default;
    };
    
    template <typename T> requires ResourceContract<T>
    class ResourceTable final : public IResourceTable
    {
        friend class ResourceManager;
        friend class Handle<T>;
        friend class ResourceTableStore;
        
        ResourceTable()
            : m_vResourceSlots(ResourceTraits<T>::kInitialSlots)
        {
        }
        
        Handle<T> InsertResource(T* pResource)
        {
            BASED_ASSERT(pResource, "Don't insert null resources into the table!");

            std::scoped_lock lock(m_mutex);

            AllocatorScope ac(ePoolIdentifier::kPersistentPool);

            size_t nSlotIndex = m_stFirstAvailableSlot;
            uint32 nGeneration;
            {
                // Make sure slot isn't valid after this because we may re-allocate the array
                
                ResourceSlot<T>& slot = m_vResourceSlots[nSlotIndex];

                slot.m_pResource = pResource;
                slot.m_nReferences = 1; // Start at 1 when we insert, creating new Handles will increment this
                slot.m_bOccupied = true;
                // Do not increment the generation here! We do that when we free the slot.

                nGeneration = slot.m_nGeneration;
            }

            bool bFoundNextSlot = false;
            for (size_t i = 0; i < m_vResourceSlots.size(); ++i)
            {
                if (!m_vResourceSlots[i].m_bOccupied)
                {
                    m_stFirstAvailableSlot = i;
                    bFoundNextSlot = true;
                    break;
                }
            }

            if (!bFoundNextSlot)
            {
                size_t nOldSize = m_vResourceSlots.size();
                size_t nNewSize = std::max(static_cast<size_t>(static_cast<double>(nOldSize) * 1.5), nOldSize + 1);
                
                m_vResourceSlots.resize(nNewSize);
                m_stFirstAvailableSlot = nOldSize;
            }

            return Handle<T>(static_cast<uint32>(nSlotIndex), nGeneration);
        }
        
        void RemoveResource(Handle<T> hResource)
        {
            BASED_ASSERT(hResource != Handle<T>::Null(), "Do not RemoveResource on a null handle!");
            if (hResource == Handle<T>::Null()) return;

            std::scoped_lock lock(m_mutex);

            ResourceSlot<T>& slot = m_vResourceSlots[hResource.m_nIndex];
            ++slot.m_nGeneration;
            slot.m_nReferences = 0;
            slot.m_bOccupied = false;
            slot.m_pResource = nullptr;

            if (hResource.m_nIndex < m_stFirstAvailableSlot) m_stFirstAvailableSlot = hResource.m_nIndex;
        }
        
        std_p::vector<ResourceSlot<T>> m_vResourceSlots;
        size_t m_stFirstAvailableSlot = 0;
        mutable std::shared_mutex m_mutex;
    };

    class ResourceTableStore final : public NonCopyable
    {
    private:
        template<Resource T> friend class Handle;
        friend class ResourceManager;

        ResourceTableStore() : NonCopyable()
        {
            BASED_ASSERT(!s_pInstance, "Do not create multiple ResourceTableStores!");
            s_pInstance = this;
        }
        ~ResourceTableStore() { s_pInstance = nullptr; }

        inline static ResourceTableStore* s_pInstance = nullptr;

        std::shared_mutex m_tablesMutex;
        std_p::vector<std::unique_ptr<IResourceTable>> m_vResourceTables;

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
                m_vResourceTables[stTypeID] = std::unique_ptr<IResourceTable>(new ResourceTable<T>());
            }

            return static_cast<ResourceTable<T>&>(*m_vResourceTables[stTypeID]);
        }
    };
}
