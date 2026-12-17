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

template <typename T>
constexpr std::string_view type_name() {
    constexpr std::string_view sig = std::source_location::current().function_name();
    
    // Parse based on compiler formatting
#if defined(__clang__)
    constexpr std::string_view prefix = "[T = ";
    constexpr std::string_view suffix = "]";
#elif defined(__GNUC__)
    constexpr std::string_view prefix = "[with T = ";
    constexpr std::string_view suffix = ";";
#elif defined(_MSC_VER)
    constexpr std::string_view prefix = "type_name<";
    constexpr std::string_view suffix = ">(void)";
#endif

    constexpr auto start = sig.find(prefix) + prefix.size();
    constexpr auto end = sig.rfind(suffix);
    return sig.substr(start, end - start);
}