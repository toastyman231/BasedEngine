#pragma once

#include "MemoryPoolAllocator.h"
#include "../BasedTypeTraits.h"
#include "../BasedDefines.h"
#include "../core/BasedLog.h"
#include "../core/BasedTypes.h"

namespace based
{
    struct MemoryPoolListElement;

    enum class ePoolIdentifier : uint8
    {
        kInvalid,
        kRootPool,
        kPersistentPool,
        kPersistentGraphicsPool, // Host visible, coherent memory (decent GPU read, fast CPU write, slow CPU read)
        kPersistentDeviceGraphicsPool, // Device local memory, optionally host visible if ReBAR can fit it all
        kTextureCPUPool,
        kTextureGPUPool, // Device local, but not host visible (even w/ ReBAR) because of GPU tiling
        kTextureSmallGPUPool, // Same as TextureGPU
        kScratchCPUPool,
        kScratchGPUPool, // Also host visible, coherent, meant for per-frame allocations
        //kReadbackGPUPool, // I don't really need this right now, so I'm just not gonna implement it, but it's host visible, coherent, cached memory
        kStagingPool, // Host visible, coherent, but not cached because we don't need to read back from it on the CPU
        // Any future engine pools go here
        kEnginePoolsCount = kStagingPool,
        kMaxEnginePools = 30,
        // Values after kMaxEnginePools are reserved for user pools
        kMaxPools = std::numeric_limits<uint8>::max()
    };
    constexpr size_t kMaxNumPools = to_underlying(ePoolIdentifier::kMaxPools);
    constexpr size_t kNumEnginePools = to_underlying(ePoolIdentifier::kEnginePoolsCount) - 1; // Don't count the root pool

    class AllocatorScope final : public NonMoveable
    {
    public:
        AllocatorScope() = delete;
        AllocatorScope(MemoryPoolHeader* pMemoryPool);
        AllocatorScope(MemoryPoolHeader* pMemoryPool, MemoryPoolHeader* pGraphicsPool);
        AllocatorScope(ePoolIdentifier poolID);
        AllocatorScope(ePoolIdentifier poolID, ePoolIdentifier graphicsPoolID);
        AllocatorScope(MemoryPoolHeader* pMemoryPool, ePoolIdentifier graphicsPoolID);
        AllocatorScope(ePoolIdentifier poolID, MemoryPoolHeader* pGraphicsPool);
        ~AllocatorScope();

    private:
        MemoryPoolHeader* m_pPreviousPool, *m_pPreviousGraphicsPool;
    };
    
    // We really want the backing memory to immediately follow this header (for CPU pools anyway)
    // so we make it NonMoveable (which includes NonCopyable) just to drive this home.
    // These pools aren't intended to be resizeable at runtime anyway
    class MemoryPoolHeader final : public NonMoveable
    {
        friend class MemoryManager;
        friend class MemoryPoolPrivateAccess;
    public:
        // Create a CPU pool using a pre-allocated chunk of memory
        template <typename T> requires EnumClassWithUnderlying<T, uint8>
        static MemoryPoolHeader* CreatePool(const char* pPoolName, T ePoolId, size_t stPool, void* pBackingMemory)
        {
            BASED_ASSERT(ms_bCreatedRootPool, "Must create root pool first!");
            BASED_ASSERT(pBackingMemory, "Invalid backing memory!");
            BASED_ASSERT(to_underlying(ePoolId) > 0, "Must pass a valid pool ID!");
            // TODO: Add proper enum printing w/ reflect-cpp
            BASED_ASSERT_FMT(ms_poolList[to_underlying(ePoolId)] == nullptr, "Already created a pool with ID {}!", ePoolId);
        
            uint8_t* pByteBase = static_cast<uint8_t*>(pBackingMemory);

            MemoryPoolHeader* pHeader = reinterpret_cast<MemoryPoolHeader*>(pByteBase);
            uint8_t* pAllocatorOffset = pByteBase + sizeof(MemoryPoolHeader);

            MemPoolTLSFAllocator* pAllocator = MemPoolTLSFAllocator::Create(pAllocatorOffset, stPool);
            uint8_t* pTrueBackingMemory = pAllocatorOffset + sizeof(MemPoolTLSFAllocator);
            BASED_ASSERT(pHeader, "Header allocation failed!");
            BASED_ASSERT(pAllocator, "Allocator registration failed!");

            new (pHeader) MemoryPoolHeader();
            strncpy(pHeader->m_pName, pPoolName, MAX_NAME_LEN - 1);
            pHeader->m_pName[MAX_NAME_LEN - 1] = '\0';
            pHeader->m_nPoolID = to_underlying(ePoolId);
            pHeader->m_stPoolSizeBytes = stPool;
            pHeader->m_pPoolAllocator = pAllocator;
            pHeader->m_pBackingMemory = pTrueBackingMemory;

            AddAndSplitPoolList(pHeader);

            return pHeader;
        }
        
        // Create a pool using an existing allocator and chunk of memory (usually a GPU pool)
        template <typename T> requires EnumClassWithUnderlying<T, uint8>
        static MemoryPoolHeader* CreatePool(const char* pPoolName, T ePoolId, size_t stPool,
            IMemoryPoolAllocator* pAllocator, void* pBackingMemory,
            ePoolIdentifier ePoolForHeader = ePoolIdentifier::kPersistentPool)
        {
            BASED_ASSERT(ms_bCreatedRootPool, "Must create root pool first!");
            BASED_ASSERT(pAllocator, "Invalid allocator pointer!");
            BASED_ASSERT(to_underlying(ePoolId) > 0, "Must pass a valid pool ID!");
            BASED_ASSERT_FMT(ms_poolList[to_underlying(ePoolId)] == nullptr, "Already created a pool with ID {}!", to_underlying(ePoolId));

            AllocatorScope ac(ePoolForHeader);
        
            MemoryPoolHeader* pHeader = new MemoryPoolHeader();
            BASED_ASSERT(pHeader, "Header pointer is not valid! Check where you got the backing memory from!");

            strncpy(pHeader->m_pName, pPoolName, MAX_NAME_LEN - 1);
            pHeader->m_pName[MAX_NAME_LEN - 1] = '\0';
            pHeader->m_nPoolID = to_underlying(ePoolId);
            pHeader->m_stPoolSizeBytes = stPool;
            pHeader->m_pPoolAllocator = pAllocator;
            pHeader->m_pBackingMemory = pBackingMemory;

            AddAndSplitPoolList(pHeader);

            return pHeader;
        }

        // We don't actually want people to use this pool, it's just for tracking stuff, so we hide it from the user
        static void CreateRootPool();
        static void AddAndSplitPoolList(MemoryPoolHeader* pHeader);
        static size_t GetPoolIndexForPointer(void* ptr);
        static MemoryPoolHeader* GetPoolForPointer(void* ptr);
        static bool DoesPoolContainPointer(void* ptr, const MemoryPoolHeader* pPool);
        static void PrintPoolsLayout();

        PoolStats GetStats();
        static void PrintPoolInfo();
        
        template <typename T> requires EnumClassWithUnderlying<T, uint8>
        static MemoryPoolHeader* GetPoolByID(T nID)
        {
            BASED_ASSERT(to_underlying(nID) > static_cast<uint8>(ePoolIdentifier::kInvalid), "Invalid pool ID!");
            BASED_ASSERT(to_underlying(nID) != static_cast<uint8>(ePoolIdentifier::kRootPool), "You cannot access the root pool!");
            return ms_poolList[to_underlying(nID)];
        }

        [[nodiscard]] size_t GetPoolSize() const { return m_stPoolSizeBytes; }
        [[nodiscard]] std::string_view GetPoolName() const { return {m_pName}; }
        [[nodiscard]] ePoolIdentifier GetPoolID() const { return static_cast<ePoolIdentifier>(m_nPoolID); }

        // This is just used to build PoolStats in GetStats, you should prefer that function
        [[nodiscard]] size_t GetPeakUsage() const { return m_stPeakUsed; }

        // Users declaring custom pools should prefer this version of GetPoolID, since it will nicely return their
        // custom pool ID type
        template <typename T> requires EnumClassWithUnderlying<T, uint8>
        [[nodiscard]] T GetUserPoolID() const
        {
            BASED_ASSERT(m_nPoolID > to_underlying(ePoolIdentifier::kMaxEnginePools),
                "User pool ID out of valid range, use GetPoolID() instead!");
            return static_cast<T>(m_nPoolID);
        }

        void AddUsage(size_t usage, bool bFree = false)
        {
            if (bFree)
                m_stCurrentUsed -= usage;
            else
                m_stCurrentUsed += usage;
            m_stPeakUsed = std::max(m_stPeakUsed, m_stCurrentUsed);
        }

        void CheckPool() const { if (m_pPoolAllocator) m_pPoolAllocator->CheckPool(); }

        static constexpr size_t MAX_NAME_LEN = 64;
        
    private:
        MemoryPoolHeader() = default;
        ~MemoryPoolHeader() = default;

        static std::vector<MemoryPoolHeader*> CollectSortedPools();

        static bool ms_bCreatedRootPool;
        static MemoryPoolHeader* ms_poolList[kMaxNumPools];
        static MemoryPoolListElement ms_poolListSorted[kMaxNumPools]; // This will only be a problem if we cut our pools up like a lot
        
        char   m_pName[MAX_NAME_LEN];
        uint8  m_nPoolID;
        size_t m_stPoolSizeBytes;
        size_t m_stCurrentUsed;
        size_t m_stPeakUsed;
        IMemoryPoolAllocator* m_pPoolAllocator;
        void* m_pBackingMemory;
        /**
        * For a GPU pool, this backing memory may be host visible, but it could also be a phantom range
        * for tracking offsets into a device local pool. You can't assume that it's actual accessible memory.
        **/
    };

    // Technically there's nothing physically stopping you from abusing this,
    // but I expect you to know better
    class MemoryPoolPrivateAccess
    {
    protected:
        static IMemoryPoolAllocator* GetAllocator(const MemoryPoolHeader& header)
        {
            return header.m_pPoolAllocator;
        }
    };

    // We're never going to be creating these ourselves, just using the ones already in the static list
    struct MemoryPoolListElement final 
    {
        MemoryPoolHeader* m_pPool;
        MemoryPoolHeader* m_pParentPool;
        uint8* m_pStartAddress;
        uint8* m_pEndAddress;
        size_t m_poolSize;
    };

    // Used to map to API specific memory types (Vulkan Memory Type Bits/D3D12 Heap Type/etc)
    // CPU visible pools will always try to be coherent if possible, but may fall back to just being host visible
    enum class eGPUMemoryRequirements : uint8 
    {
        kNone,
        kCPUVisibleRequired     = 1u << 0,
        kCPUVisiblePreferred    = 1u << 1,
        kNoCPU                  = 1u << 2,
        kDeviceLocalRequired    = 1u << 3,
        kDeviceLocalPreferred   = 1u << 4,
        kNoGPU                  = 1u << 5,
        kCPUReadbackRequired    = kCPUVisibleRequired  | 1u << 6,
        kCPUReadbackPreferred   = kCPUVisiblePreferred | 1u << 7,
        
        kBARRequired     = kCPUVisibleRequired  | kDeviceLocalRequired,
        kCPUBARPreferred = kCPUVisibleRequired  | kDeviceLocalPreferred,
        kGPUBARPreferred = kCPUVisiblePreferred | kDeviceLocalRequired,
        kCPUOnly         = kCPUVisibleRequired  | kNoGPU,
        kGPUOnly         = kDeviceLocalRequired | kNoCPU
    };
    DEFINE_ENUM_CLASS_BITWISE_OPERATORS(eGPUMemoryRequirements);

    // Currently these only matter for Vulkan, time will tell if the other graphics APIs need them
    enum class ePoolUsageIntent : uint8
    {
        kNone,
        kScratch    = 1u << 0,
        kBuffers    = 1u << 1,
    };
    DEFINE_ENUM_CLASS_BITWISE_OPERATORS(ePoolUsageIntent);
    
    struct PoolDescriptor final
    {
        const char* m_strPoolName;
        size_t m_stPoolSize;
        uint8 m_ePoolID;
        uint8 m_eParentPoolID;
        eGPUMemoryRequirements m_eGPUMemRequirements;
        ePoolUsageIntent m_ePoolUsageIntent;
        bool m_bIsGPUPool;
    };

    struct EngineMemoryPoolDescriptorList {
        std::array<std::pair<ePoolIdentifier, PoolDescriptor>, kNumEnginePools> pools;

        constexpr const PoolDescriptor* Find(ePoolIdentifier id) const {
            for (const auto& [key, value] : pools) {
                if (key == id) return &value;
            }
            return nullptr;
        }
    };

    // Prefer not setting these directly, use AllocatorScope instead
    // Because they're thread_local, returning them from a function could introduce some overhead,
    // so we just allow everyone to reference them directly where needed
    inline thread_local MemoryPoolHeader* g_pCurrentMemoryPool = nullptr;
    inline thread_local MemoryPoolHeader* g_pCurrentGraphicsPool = nullptr;

}
