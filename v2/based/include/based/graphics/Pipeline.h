#pragma once

#include "TextureEnums.h"

namespace based {
    class Shader;
    enum class eAntiAliasingMode : uint8;
    struct ShaderEntryPoint;
}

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

        // Sufficient for using as a hash key as long as the type remains simple
        auto operator<=>(const PipelineLayoutDescriptor&) const noexcept = default;
    };

    // TODO: A lot of these enums and structs should probably move out of here. Figure out where they go.
    // Probably in the GraphicsState class or whatver I end up calling it

    enum class eVertexInputRate : uint8
    {
        kVertex,
        kInstance
    };

    struct VertexBinding final
    {
        size_t m_stStride;
        uint32 m_nBinding;
        eVertexInputRate m_nInputRate;
    };

    enum class eVertexFormat : uint8
    {
        kNone,
        
        // 8-bit
        kR8_UNORM,
        kR8_SNORM,
        kR8_UINT,
        kR8_SINT,

        kR8G8_UNORM,
        kR8G8_SNORM,
        kR8G8_UINT,
        kR8G8_SINT,

        kR8G8B8A8_UNORM,
        kR8G8B8A8_SNORM,
        kR8G8B8A8_UINT,
        kR8G8B8A8_SINT,

        // 16-bit
        kR16_UNORM,
        kR16_SNORM,
        kR16_UINT,
        kR16_SINT,
        kR16_SFLOAT,

        kR16G16_UNORM,
        kR16G16_SNORM,
        kR16G16_UINT,
        kR16G16_SINT,
        kR16G16_SFLOAT,

        kR16G16B16A16_UNORM,
        kR16G16B16A16_SNORM,
        kR16G16B16A16_UINT,
        kR16G16B16A16_SINT,
        kR16G16B16A16_SFLOAT,

        // 32-bit
        kR32_UINT,
        kR32_SINT,
        kR32_SFLOAT,

        kR32G32_UINT,
        kR32G32_SINT,
        kR32G32_SFLOAT,

        kR32G32B32_UINT,
        kR32G32B32_SINT,
        kR32G32B32_SFLOAT,

        kR32G32B32A32_UINT,
        kR32G32B32A32_SINT,
        kR32G32B32A32_SFLOAT,

        // Packed
        kA2B10G10R10_UNORM_PACK32,
        kA2B10G10R10_SNORM_PACK32,
        kA2B10G10R10_UINT_PACK32,
    };

    enum class eVertexSemantic : uint8
    {
        kPosition,
        kNormal,
        kTangent,
        kBitangent,

        kTexCoord,
        kColor,

        kBlendIndices,
        kBlendWeight,

        // Optional specialized attributes
        kPointSize,
        kCustom,
    };

    struct VertexAttributeDescription final
    {
        size_t m_stOffset;
        uint32 m_nLocation;
        uint32 m_nBinding;
        eVertexFormat m_nFormat;
        // Not needed for Vulkan, but other APIs might, so we might as well track it now
        eVertexSemantic m_nSemantic;
        uint8 m_nSemanticIndex;
    };

    struct VertexInputLayout final
    {
        std::vector<VertexBinding> m_vVertexStreams;
        std::vector<VertexAttributeDescription> m_vVertexAttributes;
    };

    enum class ePrimitiveType : uint8
    {
        kPointList,
        kLineList,
        kLineStrip,
        kTriangleList,
        kTriangleStrip,
        kTriangleFan
        // No adjacency or patch lists for now, I kinda doubt I'm gonna use them
    };

    constexpr ePrimitiveType NormalizeTopologyClass(ePrimitiveType type) noexcept
    {
        switch (type)
        {
        case ePrimitiveType::kPointList:
            return ePrimitiveType::kPointList;

        case ePrimitiveType::kLineList:
        case ePrimitiveType::kLineStrip:
        /*case ePrimitiveType::kLineListWithAdjacency:
        case ePrimitiveType::kLineStripWithAdjacency:*/
            return ePrimitiveType::kLineList;

        case ePrimitiveType::kTriangleList:
        case ePrimitiveType::kTriangleStrip:
        case ePrimitiveType::kTriangleFan:
        /*case ePrimitiveType::kTriangleListWithAdjacency:
        case ePrimitiveType::kTriangleStripWithAdjacency:*/
            return ePrimitiveType::kTriangleList;

        /*case ePrimitiveType::kPatchList:
            return ePrimitiveType::kPatchList;*/

        default:
            return type;
        }
    }

    enum class eCompareOperation : uint8
    {
        kNever,
        kLess,
        kEqual,
        kLessEqual,
        kGreater,
        kNotEqual,
        kGreaterEqual,
        kAlways
    };

    enum class eBlendMode : uint8
    {
        kOpaque, // No blending
        kAlphaBlend, // RGB: SrcA + 1-SrcA, A: 1 + 1-SrcA
        kPremultipliedAlpha, // RGBA: 1 + 1-SrcA
        kAdditive, // RGB: 1 + 1-SrcA, A: 0 + 1
        kAdditivePremultiplied, // RGBA: 1 + 1
        kMultiply, // RGB: DstRGB + 0, A: DstA + 0
        kModulate, // RGB: DstRGB + SrcRGB, A: DstA + SrcA
        kScreen, // RGB: 1 + 1-SrcRGB, A: 1 + 1-SrcA
        kSubtractive // RGB: SrcA (reverse sub) 1, A: 0 + 1
    };

    enum class eCullMode : uint8
    {
        kNone,
        kFront,
        kBack,
        kAll
    };

    enum class ePolygonMode : uint8
    {
        kFill,
        kLine,
        kPoint
    };

    enum class eFaceType : uint8
    {
        kFront,
        kBack,
        kFrontAndBack
    };

    enum class eStencilOp : uint8
    {
        kKeep,
        kZero,
        kReplace,
        kIncrementClamp,
        kDecrementClamp,
        kInvert,
        kIncrementWrap,
        kDecrementWrap
    };

    enum class eFrontFace : uint8
    {
        kClockwise,
        kCounterClockwise
    };

    struct ShaderStageInfo final
    {
        std::string_view m_strName;
        eShaderStage m_nShaderStage;
        std::reference_wrapper<const Shader> m_Shader;

        bool operator==(const ShaderStageInfo& other) const noexcept
        {
            return m_strName == other.m_strName
                && m_nShaderStage == other.m_nShaderStage
                && &m_Shader.get() == &other.m_Shader.get();
        }
    };
    
    struct PipelineDescriptor final
    {
        std::vector<eTextureFormat> m_vColorAttachmentFormats;
        std::vector<eBlendMode> m_vBlendModes;
        std::vector<ShaderStageInfo> m_vShaderStages;
        std::reference_wrapper<const VertexInputLayout> m_InputLayout;
        float m_fLineWidth;
        ePrimitiveType m_nPrimitiveType;
        eTextureFormat m_nDepthAttachmentFormat;
        eTextureFormat m_nStencilAttachmentFormat;
        ePolygonMode m_nPolygonMode;
        eAntiAliasingMode m_nAntiAliasingMode;

        bool operator==(const PipelineDescriptor& other) const noexcept
        {
            return &m_InputLayout.get() == &other.m_InputLayout.get()
                && m_vShaderStages == other.m_vShaderStages
                && NormalizeTopologyClass(m_nPrimitiveType) == NormalizeTopologyClass(other.m_nPrimitiveType)
                && m_nDepthAttachmentFormat == other.m_nDepthAttachmentFormat
                && m_nStencilAttachmentFormat == other.m_nStencilAttachmentFormat
                && m_nPolygonMode == other.m_nPolygonMode
                && m_nAntiAliasingMode == other.m_nAntiAliasingMode
                && m_fLineWidth == other.m_fLineWidth
                && m_vColorAttachmentFormats == other.m_vColorAttachmentFormats
                && m_vBlendModes == other.m_vBlendModes;
        }
    };

    // Instantiations will be generated by BasedHeaderTool from marked up structs
    template <typename T>
    const VertexInputLayout& GetVertexInputLayout();
}

template <>
struct std::hash<based::PipelineLayoutDescriptor>
{
    std::size_t operator()(const based::PipelineLayoutDescriptor& desc) const noexcept
    {
        std::size_t seed = 0;
        HashCombine(seed, desc.m_stPushConstantsSize);
        HashCombine(seed, desc.m_nShaderStage);
        return seed;
    }
};

template <>
struct std::hash<based::ShaderStageInfo>
{
    std::size_t operator()(const based::ShaderStageInfo& info) const noexcept
    {
        std::size_t seed = 0;

        HashCombine(seed, info.m_strName);
        HashCombine(seed, info.m_nShaderStage);
        HashCombine(seed, &info.m_Shader.get());

        return seed;
    }
};

template <>
struct std::hash<based::PipelineDescriptor>
{
    std::size_t operator()(const based::PipelineDescriptor& desc) const noexcept
    {
        std::size_t seed = 0;

        // Hash asset addresses (must match operator== semantics)
        HashCombine(seed, &desc.m_InputLayout.get());

        // Hash normalized topology class and scalar enums
        HashCombine(seed, NormalizeTopologyClass(desc.m_nPrimitiveType));
        HashCombine(seed, desc.m_nDepthAttachmentFormat);
        HashCombine(seed, desc.m_nStencilAttachmentFormat);
        HashCombine(seed, desc.m_nPolygonMode);
        HashCombine(seed, desc.m_nAntiAliasingMode);

        // Normalize -0.0f to +0.0f so equal floats always produce identical hashes
        const float normalizedLineWidth = (desc.m_fLineWidth == 0.0f) ? 0.0f : desc.m_fLineWidth;
        HashCombine(seed, normalizedLineWidth);

        // Hash attachment format, blend mode, and shader stage vectors
        HashCombine(seed, desc.m_vColorAttachmentFormats.size());
        for (const auto format : desc.m_vColorAttachmentFormats)
        {
            HashCombine(seed, format);
        }

        HashCombine(seed, desc.m_vBlendModes.size());
        for (const auto mode : desc.m_vBlendModes)
        {
            HashCombine(seed, mode);
        }

        HashCombine(seed, desc.m_vShaderStages.size());
        for (const auto& stage : desc.m_vShaderStages)
        {
            HashCombine(seed, stage);
        }

        return seed;
    }
};
