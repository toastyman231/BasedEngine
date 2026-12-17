#pragma once

#include <concepts>
#include <type_traits>

#include <glm/glm.hpp>

#include <entt/entt.hpp>

using uint = uint32_t;
using uint8 = uint8_t;
using uint16 = uint16_t;
using uint32 = uint32_t;
using uint64 = uint64_t;

using int8 = int8_t;
using int16 = int16_t;
using int32 = int32_t;
using int64 = int64_t;

namespace based
{
    struct NonCopyable
    {
        NonCopyable() = default;
        
        NonCopyable(const NonCopyable& other) = delete;
        NonCopyable& operator=(const NonCopyable& other) = delete;

        NonCopyable(NonCopyable&& other) = default;
        NonCopyable& operator=(NonCopyable&& other) = default;
    };

    // Stuff like std::mutex where it's address is part of its value can't be moved, so I'll have this for that scenario
    // It does mess with the ability to do factories and containers like std::vector though
    struct NonMoveable
    {
        NonMoveable() = default;

        // There's really no reason to allow something to be copyable and not moveable.
        // Allowing copies would mean that std::move(myNonMoveable) would compile but silently perform a copy
        // instead of a move. I think that case should just not compile, so I delete copy constructor/assignment.
        NonMoveable(const NonMoveable& other) = delete;
        NonMoveable& operator=(const NonMoveable& other) = delete;

        NonMoveable(NonMoveable&& other) = delete;
        NonMoveable& operator=(NonMoveable&& other) = delete;
    };

    // This is so I can Rule of 5 a class without having to write all this out
    // Yes it's also moveable, but NonMoveable kind of conflicts with this
    struct ExplicitlyCopyable
    {
        ExplicitlyCopyable() = default;

        ExplicitlyCopyable(const ExplicitlyCopyable& other) = default;
        ExplicitlyCopyable& operator=(const ExplicitlyCopyable& other) = default;

        ExplicitlyCopyable(ExplicitlyCopyable&& other) = default;
        ExplicitlyCopyable& operator=(ExplicitlyCopyable&& other) = default;
    };

    using Color = glm::vec4;
    using Vec2 = glm::vec2;
    using IVec2 = glm::vec<2, uint32, glm::defaultp>;
    using Vec3 = glm::vec3;
    using IVec3 = glm::vec<3, uint32, glm::defaultp>;
    using Vec4 = glm::vec4;
    using IVec4 = glm::vec<4, uint32, glm::defaultp>;

    using Entity = entt::entity;

    struct Viewport final
    {
        Viewport(float x, float y, float width, float height, float minDepth = 0.f, float maxDepth = 1.f)
            : x(x), y(y), width(width), height(height), minDepth(minDepth), maxDepth(maxDepth) {}
        
        float x, y, width, height, minDepth, maxDepth;
    };

    struct Rect final
    {
        Rect(int32 x, int32 y, uint32 width, uint32 height)
            : x(x), y(y), width(width), height(height) {}
        
        int32 x, y;
        uint32 width, height;
    };
}
