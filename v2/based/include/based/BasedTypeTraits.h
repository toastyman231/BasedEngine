#pragma once
#include "core/UUID.h"

namespace based
{
    // A resource can explicitly instantiate this to override the defaults
    template <typename T>
    struct ResourceTraits
    {
        static constexpr size_t kInitialSlots = 64;
        static_assert(kInitialSlots > 0, "You need to start with at least 1 slot!");
    };

    // Resources must declare that they are one
    // Resources cannot have public destructors since the ResourceManager needs to clean up their handles
    // Technically they're not supposed to have any public constructors either but that's harder to enforce,
    // so we just enforce that they aren't default constructible
    // Resources also need a UUID so we can track them easily
    template <typename T>
    concept ResourceContract = requires(T t)
    {
        { T::IsResource } -> std::convertible_to<bool>;
        { t.GetUUID() } -> std::same_as<UUID>;
    } && T::IsResource && !std::is_constructible_v<T> && !std::is_destructible_v<T>;

    template <typename T>
    concept GraphicsSystem = requires(T t)
    {
        { t.BeginRender() } -> std::same_as<void>;
        { t.Render() } -> std::same_as<void>;
        { t.EndRender() } -> std::same_as<void>;
    };

    template <typename T>
    concept IsIndexType = requires(T t)
    {
        std::is_same_v<T, uint16> || std::is_same_v<T, uint32>;
    };

    // C++23 Type Traits back-ported to C++20

#if __cplusplus == 202002L || (defined(_MSVC_LANG) && _MSVC_LANG == 202002L)
    template <typename T>
    struct is_scoped_enum {
        static constexpr bool value = 
            std::is_enum_v<T> && 
            !std::is_convertible_v<T, std::underlying_type_t<T>>;
    };

    template <typename T>
    inline constexpr bool is_scoped_enum_v = is_scoped_enum<T>::value;

#else
#error "If C++ version is >= C++23, you can get rid of these custom type traits!"
#endif

    template <typename E, typename Underlying>
    concept EnumClassWithUnderlying = 
        is_scoped_enum_v<E> && 
        std::same_as<std::underlying_type_t<E>, Underlying>;

    template <typename E>
    concept EnumType = std::is_enum_v<E> || is_scoped_enum_v<E>;
}
