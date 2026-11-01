#pragma once

namespace based
{
    enum class eBufferType : uint8
    {
        kUniform,
        kStorage,
        kVertexIndex
    };

    enum class eBufferAccess : uint8
    {
        kRead,
        kWrite,
        kReadWrite
    };
    
    class IGpuBuffer : public NonCopyable
    {
        friend class ScopedMapping;
    public:
        static constexpr size_t kMaxNameLength = 32;
        
        IGpuBuffer() = default;
        virtual ~IGpuBuffer() = default;
        
        class ScopedMapping final : public NonCopyable
        {
            friend class IGpuBuffer;
        public:
            ~ScopedMapping()
            {
                m_BufferRef.get().OnUnmap();
            }

            template <typename T>
            T& operator[](const size_t& index) noexcept
            {
                BASED_ASSERT(index < m_nNumElements, "Invalid index!");
                BASED_ASSERT(m_pBaseAddress, "No valid base address!");
                BASED_ASSERT(sizeof(T) == m_stElementSize, "Requested type size does not match buffer element size!");
                
                uint8_t* elementPtr = m_pBaseAddress + (index * m_stElementSize);
                return *reinterpret_cast<T*>(elementPtr);
            }

            template <typename T>
            class View final
            {
            public:
                View(uint8* pBaseAddress, size_t nNumElements, size_t stElementSize)
                    : m_pBaseAddress(pBaseAddress)
                    , m_nNumElements(nNumElements)
                    , m_stStride(stElementSize)
                {
                    BASED_ASSERT_FMT(sizeof(T) == m_stStride,
                        "Requested type size {} does not match buffer element size {}!",
                        MemSize{sizeof(T)}, MemSize{m_stStride});
                }

                T& operator[](size_t index) noexcept
                {
                    BASED_ASSERT(index < m_nNumElements, "Invalid index!");
                    BASED_ASSERT(m_pBaseAddress, "No valid base address!");
                    return *reinterpret_cast<T*>(m_pBaseAddress + (index * m_stStride));
                }
                
                class Iterator
                {
                public:
                    using iterator_category = std::forward_iterator_tag;
                    using difference_type = std::ptrdiff_t;
                    using value_type = T;
                    using pointer = T*;
                    using reference = T&;

                    explicit Iterator(uint8* ptr, size_t stElementSize)
                        : m_ptr(ptr)
                        , m_stride(stElementSize)
                    {}

                    reference operator*() const { return *reinterpret_cast<pointer>(m_ptr); }

                    pointer operator->() { return reinterpret_cast<pointer>(m_ptr); }

                    Iterator& operator++()
                    {
                        m_ptr += m_stride;
                        return *this;
                    }

                    Iterator operator++(int) // Not T, the parameter is just a dummy
                    {
                        Iterator temp = *this;
                        m_ptr += m_stride;
                        return temp;
                    }

                    friend bool operator==(const Iterator& a, const Iterator& b) { return a.m_ptr == b.m_ptr; }
                    friend bool operator!=(const Iterator& a, const Iterator& b) { return a.m_ptr != b.m_ptr; }

                private:
                    uint8* m_ptr;
                    size_t m_stride;
                };

                Iterator begin() { return Iterator(m_pBaseAddress, m_stStride); }
                Iterator end() { return Iterator(m_pBaseAddress + (m_nNumElements * m_stStride), m_stStride); }

                bool IsValid() const noexcept
                {
                    return m_pBaseAddress != nullptr && m_nNumElements > 0 && m_stStride > 0;
                }

            private:
                uint8* m_pBaseAddress;
                size_t m_nNumElements;
                size_t m_stStride;
            };

            template <typename T>
            View<T> As() & noexcept
            {
                BASED_ASSERT(m_pBaseAddress, "Can't view a nullptr mapping!");
                return View<T>(m_pBaseAddress, m_nNumElements, m_stElementSize);
            }

            template <typename T>
            View<T> As() && = delete; // Can't make a view from a temporary mapping
            
        private:
            ScopedMapping(IGpuBuffer& bufferRef, void* pBaseAddress, size_t nNumElements, size_t stElementSize)
                : m_BufferRef(bufferRef)
            {
                BASED_ASSERT(pBaseAddress, "Don't pass a nullptr to ScopedMapping!");
                m_pBaseAddress = static_cast<uint8*>(pBaseAddress);
                m_nNumElements = nNumElements;
                m_stElementSize = stElementSize;
            }

            std::reference_wrapper<IGpuBuffer> m_BufferRef;
            uint8* m_pBaseAddress = nullptr;
            size_t m_nNumElements = 0;
            size_t m_stElementSize = 0;
        };
        
        void Destroy()
        {
            BASED_ASSERT(m_bCreated, "Cannot destroy a buffer that has not been created!");
            if (!m_bCreated) return;
            OnDestroy();
            m_nNumElements = m_stElementSize = 0;
            m_bIsMapped = m_bCreated = false;
        }

        template <typename T>
        bool Set(std::span<const T> data)
        {
            return OnSetRaw(data.data(), data.size(), sizeof(T), m_eBufferType);
        }

        ScopedMapping GetMapping(eBufferAccess nBufferAccess)
        {
            BASED_ASSERT(m_bCreated && !m_bIsMapped, "Bad state for Map!");
            uint8* p = OnMap(nBufferAccess);
            m_bIsMapped = true;
            m_eLastBufferAccess = nBufferAccess;
            return { *this, p, m_nNumElements, m_stElementSize };
        }

        std::string_view GetName() const { return m_strName; }
        size_t GetNumElements() const { return m_nNumElements; }
        size_t GetElementSize() const { return m_stElementSize; }
        eBufferType GetType()    const { return m_eBufferType; }
        bool IsCreated() const { return m_bCreated; }

    protected:

        virtual bool   OnCreate(
            const char* pName,
            size_t nNumElements,
            size_t stElementSize,
            eBufferType eBufferType = eBufferType::kUniform,
            void* pInitialData = nullptr) = 0;
        virtual void   OnDestroy() = 0;
        virtual bool   OnSetRaw(void* pData, size_t nNumElements, size_t stElementSize, eBufferType eBufferType) = 0;
        virtual uint8* OnMap(eBufferAccess nBufferAccess) = 0;
        virtual bool   OnUnmap() = 0;
        
        ScopedMapping MakeScopedMapping(void* pBaseAddress, size_t nNumElements, size_t stElementSize)
        {
            return { *this, pBaseAddress, nNumElements, stElementSize };
        }

        // Making these protected allows GpuBuffer to access them since all these classes descend from NonCopyable
        // Idk if that's really a best practice, but it does make my life easier
        char m_strName[kMaxNameLength] = "Default Buffer";
        size_t m_nNumElements = 0;
        size_t m_stElementSize = 0;
        eBufferType m_eBufferType = eBufferType::kUniform;
        eBufferAccess m_eLastBufferAccess = eBufferAccess::kRead;
        bool m_bIsMapped = false;
        bool m_bCreated = false;
    };
}
