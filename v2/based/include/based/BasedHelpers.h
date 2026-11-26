#pragma once

#include <rfl.hpp>

#include "BasedTypeTraits.h"

namespace based
{
    // This has the benefit of type safety where a macro has none. Woo C++20!
    template <EnumType Enum>
    constexpr bool HasBit(Enum value, Enum bits)
    {
        auto b = to_underlying(bits);
        return (to_underlying(value) & b) == b;
    }

    template <EnumType Enum>
    constexpr std::string_view EnumToString(Enum e)
    {
        return enchantum::to_string(e);
    }

    template <EnumType Enum>
    constexpr Enum StringToEnum(const std::string_view& string, Enum defaultValue)
    {
        auto result = enchantum::cast<Enum>(string);
        if (result.has_value()) return result.value();

        return defaultValue;
    }

    template <typename Enum> requires std::is_enum_v<Enum>
    [[nodiscard]] constexpr std::underlying_type_t<Enum> to_underlying(Enum e) noexcept 
    {
        return static_cast<std::underlying_type_t<Enum>>(e);
    }

    template <EnumType Enum>
    constexpr bool HasMultipleBits(Enum value)
    {
        return std::popcount(to_underlying<Enum>(value)) > 1;
    }
}

template <typename T>
void HashCombine(std::size_t& seed, const T& val) noexcept
{
    seed ^= std::hash<T>{}(val) + 0x9e3779b97f4a7c15ULL + (seed << 6) + (seed >> 2);
}