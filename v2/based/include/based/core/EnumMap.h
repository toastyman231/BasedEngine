#pragma once

#include "../BasedDefines.h"

namespace based
{
    template <typename From, typename To, size_t Size = static_cast<size_t>(From::kCount)>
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

    private:
        std::array<Mapping, Size> m_mappings{};
    };
}
