#include "pch.h"
#include "memory/MemoryManager.h"

#include "memory/MemoryPoolAllocator.h"
#include "memory/MemoryPoolHeader.h"
#include "memory/PlatformMemUtils.h"

namespace based
{
    static BootstrapAllocator* g_pBootstrapAllocator = nullptr;
    static std::recursive_mutex allocMutex;

    void* MemoryManager::MemAlign(const MemoryPoolHeader* pHeader, size_t size, size_t alignment) noexcept
    {
        if (!pHeader && BootstrapAllocator::ShouldUseBootstrap())
        {
            std::scoped_lock lock(allocMutex);
            
            if (!g_pBootstrapAllocator)
            {
                size_t bootstrapPoolControlSize = sizeof(BootstrapAllocator);
                void* pBootstrapPool = AllocateSystemMemory(bootstrapPoolControlSize + sizeof(MemoryPoolHeader));
                g_pBootstrapAllocator = BootstrapAllocator::Create(pBootstrapPool);

                if (!g_pBootstrapAllocator) return nullptr;
            }

            void* ptr = g_pBootstrapAllocator->Allocate(size, alignment);
            if (!ptr)
            {
                BASED_SIMPLE_ASSERT(false, "Couldn't allocate {} bytes from bootstrap pool!", size);
            }
            return ptr;
        }

        BASED_ASSERT(pHeader, "Cannot allocate from a null pool!");
        if (!pHeader) return nullptr;

        std::scoped_lock lock(allocMutex);
        
        if (pHeader->m_pPoolAllocator)
        {
            void* ptr = pHeader->m_pPoolAllocator->Allocate(size, alignment);
#if BASED_CONFIG_DEBUG
            if (ptr)
            {
                pHeader->m_pPoolAllocator->TrackUsageForPool(const_cast<MemoryPoolHeader*>(pHeader), ptr);
            } else
            {
                MemoryPoolHeader::PrintPoolsLayout();
                MemoryPoolHeader::PrintPoolInfo();
                BASED_ASSERT_FMT(false, "Couldn't allocate {} from pool {}!", MemSize{size},
                    to_underlying(pHeader->GetPoolID()));
            }
#endif
            return ptr;
        }

        BASED_FATAL("Trying to allocate when there is no valid allocator for pool {}! This could cause an OS allocation!",
            pHeader->m_nPoolID);
        return nullptr;
    }

    void* MemoryManager::MemAlign(size_t size, size_t alignment) noexcept
    {
        if (BootstrapAllocator::ShouldUseBootstrap())
        {
            return MemAlign(nullptr, size, alignment);
        }
        // This does mean background threads can thrash the persistent pool, so we should keep an eye on this
        if (!g_pCurrentMemoryPool) g_pCurrentMemoryPool = MemoryPoolHeader::GetPoolByID(ePoolIdentifier::kPersistentPool);

        if (g_pCurrentMemoryPool)
        {
            return MemAlign(g_pCurrentMemoryPool, size, alignment);
        }

        BASED_FATAL("Trying to allocate when there is no valid pool! This could cause an OS allocation!");
        return nullptr;
    }

    void* MemoryManager::MemRealloc(void* ptr, size_t size) noexcept
    {
        if (BootstrapAllocator::ShouldUseBootstrap())
        {
            BASED_ASSERT(false, "Shouldn't be reallocating things from the bootstrap allocator!");
            return nullptr;
        }

        if (!g_pCurrentMemoryPool) g_pCurrentMemoryPool = MemoryPoolHeader::GetPoolByID(ePoolIdentifier::kPersistentPool);

        if (g_pCurrentMemoryPool && g_pCurrentMemoryPool->m_pPoolAllocator)
        {
            std::scoped_lock lock(allocMutex);
            
#if BASED_CONFIG_DEBUG
            size_t stOldSize = g_pCurrentMemoryPool->m_pPoolAllocator->GetSizeForAllocation(ptr);
#endif
            void* ptr_out = g_pCurrentMemoryPool->m_pPoolAllocator->Reallocate(ptr, size);
#if BASED_CONFIG_DEBUG
            if (ptr_out)
            {
                g_pCurrentMemoryPool->m_pPoolAllocator->TrackUsageForPool(g_pCurrentMemoryPool, ptr_out, stOldSize);
            } else
            {
                MemoryPoolHeader::PrintPoolsLayout();
                MemoryPoolHeader::PrintPoolInfo();
                BASED_ASSERT_FMT(false, "Couldn't reallocate {} from pool {}!", MemSize{size},
                    to_underlying(g_pCurrentMemoryPool->GetPoolID()));
            }
#endif
            return ptr_out;
        }

        BASED_FATAL("Trying to reallocate when there is no valid pool! This could cause an OS allocation!");
        return nullptr;
    }

    void MemoryManager::MemFree(void* ptr) noexcept
    {
        if (!ptr) return;

        if (g_pBootstrapAllocator->IsPointerFromAllocator(ptr))
            return; // bootstrap allocs are never individually freed

        std::scoped_lock lock(allocMutex);

        // In many cases this is a simple pointer bounds check, very quick and easy way to tell if we have the
        // right pool. If we definitely don't, then we spend the slightly extra effort to search for the correct one.
        const bool bIsInCurrentPool = g_pCurrentMemoryPool && g_pCurrentMemoryPool->m_pPoolAllocator
            && g_pCurrentMemoryPool->m_pPoolAllocator->IsPointerFromAllocator(ptr);
        
        if (g_pCurrentMemoryPool && g_pCurrentMemoryPool->m_pPoolAllocator && bIsInCurrentPool)
        {
            return g_pCurrentMemoryPool->m_pPoolAllocator->Deallocate(ptr);
        }
        
        if (g_pCurrentMemoryPool && !bIsInCurrentPool)
        {
            MemoryPoolHeader* pActualPool = MemoryPoolHeader::GetPoolForPointer(ptr);
            BASED_ASSERT_FMT(false, "Trying to de-allocate from pool {} but ptr was from pool {}!",
                g_pCurrentMemoryPool->GetPoolName(), pActualPool ? pActualPool->GetPoolName() : "INVALID POOL");
            if (pActualPool && pActualPool->m_pPoolAllocator)
                return pActualPool->m_pPoolAllocator->Deallocate(ptr); // In case we want to continue past the assert
        } else if (!bIsInCurrentPool)
        {
            MemoryPoolHeader* pActualPool = MemoryPoolHeader::GetPoolForPointer(ptr);
            BASED_ASSERT_FMT(false, "Trying to de-allocate from INVALID POOL but ptr was from pool {}!",
                pActualPool ? pActualPool->GetPoolName() : "INVALID POOL");
            if (pActualPool && pActualPool->m_pPoolAllocator)
                return pActualPool->m_pPoolAllocator->Deallocate(ptr); // In case we want to continue past the assert
        }

        BASED_FATAL("Unable to de-allocate {}", ptr);
    }

    void* MemoryManager::GraphicsMemAlign(size_t size, size_t alignment) noexcept
    {
        std::scoped_lock lock(allocMutex);
        
        if (g_pCurrentGraphicsPool && g_pCurrentGraphicsPool->m_pPoolAllocator)
        {
            void* ptr = g_pCurrentGraphicsPool->m_pPoolAllocator->Allocate(size, alignment);
#if BASED_CONFIG_DEBUG
            if (ptr)
            {
                g_pCurrentGraphicsPool->m_pPoolAllocator->TrackUsageForPool(g_pCurrentGraphicsPool, ptr);
            } else
            {
                MemoryPoolHeader::PrintPoolsLayout();
                MemoryPoolHeader::PrintPoolInfo();
                BASED_ASSERT_FMT(false, "Couldn't allocate {} from pool {}!", MemSize{size},
                    to_underlying(g_pCurrentGraphicsPool->GetPoolID()));
            }
#endif
            return ptr;
        }

        BASED_FATAL("Trying to allocate when there is no valid pool!");
        return nullptr;
    }

    void MemoryManager::GraphicsMemFree(void* ptr) noexcept
    {
        if (!ptr) return;

        std::scoped_lock lock(allocMutex);

        // In many cases this is a simple pointer bounds check, very quick and easy way to tell if we have the
        // right pool. If we definitely don't, then we spend the slightly extra effort to search for the correct one.
        const bool bIsInCurrentPool = g_pCurrentGraphicsPool && g_pCurrentGraphicsPool->m_pPoolAllocator
            && g_pCurrentGraphicsPool->m_pPoolAllocator->IsPointerFromAllocator(ptr);
        
        if (g_pCurrentGraphicsPool && g_pCurrentGraphicsPool->m_pPoolAllocator && bIsInCurrentPool)
        {
            return g_pCurrentGraphicsPool->m_pPoolAllocator->Deallocate(ptr);
        }
        
        if (g_pCurrentGraphicsPool && !bIsInCurrentPool)
        {
            MemoryPoolHeader* pActualPool = MemoryPoolHeader::GetPoolForPointer(ptr);
            BASED_ASSERT_FMT(false, "Trying to de-allocate from pool {} but ptr was from pool {}!",
                g_pCurrentGraphicsPool->GetPoolName(), pActualPool ? pActualPool->GetPoolName() : "INVALID POOL");
            if (pActualPool && pActualPool->m_pPoolAllocator)
                return pActualPool->m_pPoolAllocator->Deallocate(ptr); // In case we want to continue past the assert
        } else if (!bIsInCurrentPool)
        {
            MemoryPoolHeader* pActualPool = MemoryPoolHeader::GetPoolForPointer(ptr);
            BASED_ASSERT_FMT(false, "Trying to de-allocate from INVALID POOL but ptr was from pool {}!",
                pActualPool ? pActualPool->GetPoolName() : "INVALID POOL");
            if (pActualPool && pActualPool->m_pPoolAllocator)
                return pActualPool->m_pPoolAllocator->Deallocate(ptr); // In case we want to continue past the assert
        }

        BASED_FATAL("Unable to de-allocate {}", ptr);
    }
}
