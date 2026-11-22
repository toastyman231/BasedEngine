#pragma once

#ifdef __SLANG__
    typealias Mat4 = float4x4;
    typealias Vec2 = float2;
    typealias Vec3 = float3;
    typealias Vec4 = float4;
    typealias uint64 = uint64_t;
    typealias uint32 = uint32_t;
    typealias uint16 = uint16_t;
    typealias uint8  = uint8_t;

    #ifdef BASED_USE_BUFFER_DEVICE_ADDRESS
        #define UniformParameter(T, name) uniform T* name
        #define ParameterArray(T, num, name) T name[num]
    #else
        #define UniformParameter(T, name) ParameterBlock<T> name
        #define ParameterArray(T, num, name) StructuredBuffer<T> name
    #endif
#endif