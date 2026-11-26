#pragma once

#include "../BasedDefines.h"

namespace based
{
    template <typename From, typename To, size_t Size = enchantum::count<From>>
    class EnumMap final
    {
    public:
        struct Mapping
        {
            From engine_value;
            To api_value;
        };

        template <size_t N>
        consteval EnumMap(const std::array<Mapping, N>& mappings)
            : m_mappings(mappings)
        {
            static_assert(N == Size, "EnumMap mapping count does not match Size!");

            for (size_t i = 0; i < N; ++i)
            {
                for (size_t j = i + 1; j < N; ++j)
                {
                    if (mappings[i].engine_value == mappings[j].engine_value)
                    {
                        detail::InvalidCompileTimeOperation();
                    }
                }
            }
        }

        constexpr To map(From value) const
        {
            for (const auto& mapping : m_mappings)
            {
                if (mapping.engine_value == value)
                    return mapping.api_value;
            }

            BASED_ASSERT_FMT(false, "Could not find a value for {}!", value);
            return To{};
        }

        constexpr From map(To value) const
        {
            for (const auto& mapping : m_mappings)
            {
                if (mapping.api_value == value)
                    return mapping.engine_value;
            }

            BASED_ASSERT_FMT(false, "Could not find a value for {}!", value);
            return static_cast<From>(0);
        }

        auto begin() noexcept { return m_mappings.begin(); }
        auto begin() const noexcept { return m_mappings.begin(); }
        auto cbegin() noexcept { return m_mappings.cbegin(); }
        auto cbegin() const noexcept { return m_mappings.cbegin(); }

        auto end() noexcept { return m_mappings.end(); }
        auto end() const noexcept { return m_mappings.end(); }
        auto cend() noexcept { return m_mappings.cend(); }
        auto cend() const noexcept { return m_mappings.cend(); }

        struct Iterator
        {
            using iterator_category = std::forward_iterator_tag;
            using difference_type = std::ptrdiff_t;
            using value_type = Mapping;
            using pointer = Mapping*;
            using reference = Mapping&;

            Iterator(pointer ptr = nullptr) : m_ptr(ptr) {}

            reference operator*() const { return *m_ptr; }
            pointer operator->() const { return m_ptr; }

            Iterator& operator++()
            {
                ++m_ptr;
                return *this;
            }
            Iterator operator++(int)
            {
                Iterator temp = *this;
                ++(*this);
                return temp;
            }

            friend bool operator==(const Iterator& a, const Iterator& b) { 
                return a.m_ptr == b.m_ptr; 
            }
            friend bool operator!=(const Iterator& a, const Iterator& b) { 
                return a.m_ptr != b.m_ptr; 
            }

        private:
            pointer m_ptr;
        };

    private:
        std::array<Mapping, Size> m_mappings{};
    };
}
