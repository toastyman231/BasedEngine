#pragma once

#ifdef __SLANG__
    #define Mat4 float4x4
    #define Vec2 float2
    #define Vec3 float3
    #define Vec4 float4

    #ifdef BASED_USE_BUFFER_DEVICE_ADDRESS
        #define UniformParameter(T, name) uniform T* name
        #define ParameterArray(T, num, name) T name[num]
    #else
        #define UniformParameter(T, name) ParameterBlock<T> name
        #define ParameterArray(T, num, name) StructuredBuffer<T> name
    #endif
#endif