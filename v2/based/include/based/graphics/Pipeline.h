#pragma once

namespace based
{
    enum class eShaderStage : uint32
    {
        kNone = 0,
        kVertex                 = 1 << 0,
        kTessellationControl    = 1 << 1,
        kTessellationEvaluation = 1 << 2,
        kGeometry               = 1 << 3,
        kFragment               = 1 << 4,
        kCompute                = 1 << 5,
        // For mesh shaders, if I ever decide to use them
        kMesh                   = 1 << 6,
        kTask                   = 1 << 7,
        // For ray tracing, when I eventually get around to that
        kRayGen                 = 1 << 8,
        kAnyHit                 = 1 << 9,
        kClosestHit             = 1 << 10,
        kMiss                   = 1 << 11,
        kIntersection           = 1 << 12,
        kCallable               = 1 << 13,

        kAllGraphics            = kVertex | kTessellationControl | kTessellationEvaluation | kGeometry | kFragment,
        kAll                    = std::numeric_limits<uint32>::max()
    };
    DEFINE_ENUM_CLASS_BITWISE_OPERATORS(eShaderStage);
    
    struct PipelineLayoutDescriptor final
    {
        size_t m_stPushConstantsSize;
        eShaderStage m_nShaderStage;
        
    };
}
