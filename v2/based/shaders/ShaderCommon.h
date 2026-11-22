#pragma once

#include "ShaderCompat.h"

namespace based
{
    // Each one of these is a pointer to either a single data buffer used for that stage OR
    // a pointer to a struct containing more pointers to the multiple shader data buffers that stage needs.
    // This way no one needs to manually mark up the push constant offsets on their shader data, and they're
    // not limited to 128 bytes / 8 bytes / N shader stages.
    struct UniformData
    {
        uint64 Entry;       // Vertex, Mesh, Compute, RayGen
        uint64 Control;     // TessellationControl, Task, AnyHit
        uint64 Evaluation;  // TessellationEvaluation, ClosestHit
        uint64 Geometry;    // Geometry, Intersection
        uint64 Shading;     // Fragment, Miss
        uint64 Callable;    // Callable
    };
#ifdef __SLANG__
    // Can't use ParameterBlock here because Vulkan expects that that will allocate a descriptor set
    [[vk::push_constant]] ConstantBuffer<UniformData> g_UniformData;
#endif

    struct ShaderGlobals
    {
        Mat4 matProjection;
        Mat4 matView;
        Vec4 vEyePos;
        float fTime;
    };
}