#pragma once

#include <vulkan/vulkan.hpp>

#include "../../core/EnumMap.h"
#include "../Pipeline.h"
#include "../TextureEnums.h"

namespace based
{
    using FilterMap = EnumMap<eTextureFilter, vk::Filter>;
    constexpr FilterMap VulkanFilterMap{
        std::array{
            FilterMap::Mapping{eTextureFilter::kNearest, vk::Filter::eNearest},
            FilterMap::Mapping{eTextureFilter::kLinear, vk::Filter::eLinear}
        }
    };

    using WrapMap = EnumMap<eTextureWrapMode, vk::SamplerAddressMode>;
    constexpr WrapMap VulkanWrapMap{
        std::array{
            WrapMap::Mapping{eTextureWrapMode::kRepeat, vk::SamplerAddressMode::eRepeat},
            WrapMap::Mapping{eTextureWrapMode::kMirroredRepeat, vk::SamplerAddressMode::eMirroredRepeat},
            WrapMap::Mapping{eTextureWrapMode::kClampEdge, vk::SamplerAddressMode::eClampToEdge},
            WrapMap::Mapping{eTextureWrapMode::kClampBorder, vk::SamplerAddressMode::eClampToBorder}
        }
    };

    using TextureTypeMap = EnumMap<eTextureType, vk::ImageViewType>;
    constexpr TextureTypeMap VulkanTextureTypeMap{
        std::array{
            TextureTypeMap::Mapping{eTextureType::k2D, vk::ImageViewType::e2D},
            TextureTypeMap::Mapping{eTextureType::k3D, vk::ImageViewType::e3D},
            TextureTypeMap::Mapping{eTextureType::kCube, vk::ImageViewType::eCube},
            TextureTypeMap::Mapping{eTextureType::k1D, vk::ImageViewType::e1D},
            TextureTypeMap::Mapping{eTextureType::k1DArray, vk::ImageViewType::e1DArray},
            TextureTypeMap::Mapping{eTextureType::k2DArray, vk::ImageViewType::e2DArray},
            TextureTypeMap::Mapping{eTextureType::kCubeArray, vk::ImageViewType::eCubeArray},
        }
    };

    using AltTextureTypeMap = EnumMap<eTextureType, vk::ImageType>;
    constexpr AltTextureTypeMap VulkanAltTextureTypeMap{
        std::array{
            AltTextureTypeMap::Mapping{eTextureType::k2D, vk::ImageType::e2D},
            AltTextureTypeMap::Mapping{eTextureType::k3D, vk::ImageType::e3D},
            AltTextureTypeMap::Mapping{eTextureType::kCube, vk::ImageType::e2D},
            AltTextureTypeMap::Mapping{eTextureType::k1D, vk::ImageType::e1D},
            AltTextureTypeMap::Mapping{eTextureType::k1DArray, vk::ImageType::e2D},
            AltTextureTypeMap::Mapping{eTextureType::k2DArray, vk::ImageType::e2D},
            AltTextureTypeMap::Mapping{eTextureType::kCubeArray, vk::ImageType::e2D},
        }
    };

    using TextureFormatMap = EnumMap<eTextureFormat, vk::Format>;
    constexpr TextureFormatMap VulkanTextureFormatMap{
        std::array{
            TextureFormatMap::Mapping{eTextureFormat::kNone,     vk::Format::eUndefined},
            // Color
            TextureFormatMap::Mapping{eTextureFormat::kRGBA8_UNORM,     vk::Format::eR8G8B8A8Unorm},
            TextureFormatMap::Mapping{eTextureFormat::kRGBA8_SRGB,      vk::Format::eR8G8B8A8Srgb},
            TextureFormatMap::Mapping{eTextureFormat::kBGRA8_UNORM,     vk::Format::eB8G8R8A8Unorm},
            TextureFormatMap::Mapping{eTextureFormat::kBGRA8_SRGB,      vk::Format::eB8G8R8A8Srgb},
            TextureFormatMap::Mapping{eTextureFormat::kRGBA16_SFLOAT,   vk::Format::eR16G16B16A16Sfloat},
            TextureFormatMap::Mapping{eTextureFormat::kRGBA32_SFLOAT,   vk::Format::eR32G32B32A32Sfloat},

            // Depth
            TextureFormatMap::Mapping{eTextureFormat::kD32_SFLOAT_S8_UINT,  vk::Format::eD32SfloatS8Uint},
            TextureFormatMap::Mapping{eTextureFormat::kD32_SFLOAT,          vk::Format::eD32Sfloat},
            TextureFormatMap::Mapping{eTextureFormat::kD24_UNORM_S8_UINT,   vk::Format::eD24UnormS8Uint},
            TextureFormatMap::Mapping{eTextureFormat::kD16_UNORM,           vk::Format::eD16Unorm},

            // Compressed
            TextureFormatMap::Mapping{eTextureFormat::kBC7_UNORM,        vk::Format::eBc7UnormBlock},
            TextureFormatMap::Mapping{eTextureFormat::kBC7_SRGB,         vk::Format::eBc7SrgbBlock},
            TextureFormatMap::Mapping{eTextureFormat::kBC5_UNORM,        vk::Format::eBc5UnormBlock},
            TextureFormatMap::Mapping{eTextureFormat::kBC4_UNORM,        vk::Format::eBc4UnormBlock},
            TextureFormatMap::Mapping{eTextureFormat::kBC1_RGB_UNORM,    vk::Format::eBc1RgbUnormBlock},
            TextureFormatMap::Mapping{eTextureFormat::kASTC_4x4_UNORM,   vk::Format::eAstc4x4UnormBlock},
            TextureFormatMap::Mapping{eTextureFormat::kASTC_4x4_SRGB,    vk::Format::eAstc4x4SrgbBlock},
            TextureFormatMap::Mapping{eTextureFormat::kASTC_6x6_UNORM,   vk::Format::eAstc6x6UnormBlock},
            TextureFormatMap::Mapping{eTextureFormat::kASTC_6x6_SRGB,    vk::Format::eAstc6x6SrgbBlock},
            TextureFormatMap::Mapping{eTextureFormat::kASTC_8x8_UNORM,   vk::Format::eAstc8x8UnormBlock},
            TextureFormatMap::Mapping{eTextureFormat::kASTC_8x8_SRGB,    vk::Format::eAstc8x8SrgbBlock},

            // Others
            TextureFormatMap::Mapping{eTextureFormat::kRGB32_SFLOAT,     vk::Format::eR32G32B32Sfloat},
            TextureFormatMap::Mapping{eTextureFormat::kRG32_SFLOAT,      vk::Format::eR32G32Sfloat},
        }
    };

    using ShaderStageMap = EnumMap<eShaderStage, vk::ShaderStageFlagBits, 14>;
    constexpr ShaderStageMap VulkanShaderStageMap{
        std::array{
            ShaderStageMap::Mapping{eShaderStage::kVertex, vk::ShaderStageFlagBits::eVertex},
            ShaderStageMap::Mapping{eShaderStage::kTessellationControl, vk::ShaderStageFlagBits::eTessellationControl},
            ShaderStageMap::Mapping{eShaderStage::kTessellationEvaluation, vk::ShaderStageFlagBits::eTessellationEvaluation},
            ShaderStageMap::Mapping{eShaderStage::kGeometry, vk::ShaderStageFlagBits::eGeometry},
            ShaderStageMap::Mapping{eShaderStage::kFragment, vk::ShaderStageFlagBits::eFragment},
            ShaderStageMap::Mapping{eShaderStage::kCompute, vk::ShaderStageFlagBits::eCompute},
            ShaderStageMap::Mapping{eShaderStage::kMesh, vk::ShaderStageFlagBits::eMeshEXT},
            ShaderStageMap::Mapping{eShaderStage::kTask, vk::ShaderStageFlagBits::eTaskEXT},
            ShaderStageMap::Mapping{eShaderStage::kRayGen, vk::ShaderStageFlagBits::eRaygenKHR},
            ShaderStageMap::Mapping{eShaderStage::kAnyHit, vk::ShaderStageFlagBits::eAnyHitKHR},
            ShaderStageMap::Mapping{eShaderStage::kClosestHit, vk::ShaderStageFlagBits::eClosestHitKHR},
            ShaderStageMap::Mapping{eShaderStage::kMiss, vk::ShaderStageFlagBits::eMissKHR},
            ShaderStageMap::Mapping{eShaderStage::kIntersection, vk::ShaderStageFlagBits::eIntersectionKHR},
            ShaderStageMap::Mapping{eShaderStage::kCallable, vk::ShaderStageFlagBits::eCallableKHR}
        }
    };
    
    using InputRateMap = EnumMap<eVertexInputRate, vk::VertexInputRate>;
    constexpr InputRateMap VulkanInputRateMap = {
        std::array{
            InputRateMap::Mapping{eVertexInputRate::kVertex, vk::VertexInputRate::eVertex},
            InputRateMap::Mapping{eVertexInputRate::kInstance, vk::VertexInputRate::eInstance}
        }
    };

    using VertexFormatMap = EnumMap<eVertexFormat, vk::Format>;
    constexpr VertexFormatMap VulkanVertexFormatMap{
        std::array{
            VertexFormatMap::Mapping{eVertexFormat::kNone, vk::Format::eUndefined},

            // 8-bit
            VertexFormatMap::Mapping{eVertexFormat::kR8_UNORM,          vk::Format::eR8Unorm},
            VertexFormatMap::Mapping{eVertexFormat::kR8_SNORM,          vk::Format::eR8Snorm},
            VertexFormatMap::Mapping{eVertexFormat::kR8_UINT,           vk::Format::eR8Uint},
            VertexFormatMap::Mapping{eVertexFormat::kR8_SINT,           vk::Format::eR8Sint},

            VertexFormatMap::Mapping{eVertexFormat::kR8G8_UNORM,        vk::Format::eR8G8Unorm},
            VertexFormatMap::Mapping{eVertexFormat::kR8G8_SNORM,        vk::Format::eR8G8Snorm},
            VertexFormatMap::Mapping{eVertexFormat::kR8G8_UINT,         vk::Format::eR8G8Uint},
            VertexFormatMap::Mapping{eVertexFormat::kR8G8_SINT,         vk::Format::eR8G8Sint},

            VertexFormatMap::Mapping{eVertexFormat::kR8G8B8A8_UNORM,    vk::Format::eR8G8B8A8Unorm},
            VertexFormatMap::Mapping{eVertexFormat::kR8G8B8A8_SNORM,    vk::Format::eR8G8B8A8Snorm},
            VertexFormatMap::Mapping{eVertexFormat::kR8G8B8A8_UINT,     vk::Format::eR8G8B8A8Uint},
            VertexFormatMap::Mapping{eVertexFormat::kR8G8B8A8_SINT,     vk::Format::eR8G8B8A8Sint},

            // 16-bit
            VertexFormatMap::Mapping{eVertexFormat::kR16_UNORM,             vk::Format::eR16Unorm},
            VertexFormatMap::Mapping{eVertexFormat::kR16_SNORM,             vk::Format::eR16Snorm},
            VertexFormatMap::Mapping{eVertexFormat::kR16_UINT,              vk::Format::eR16Uint},
            VertexFormatMap::Mapping{eVertexFormat::kR16_SINT,              vk::Format::eR16Sint},
            VertexFormatMap::Mapping{eVertexFormat::kR16_SFLOAT,            vk::Format::eR16Sfloat},

            VertexFormatMap::Mapping{eVertexFormat::kR16G16_UNORM,         vk::Format::eR16G16Unorm},
            VertexFormatMap::Mapping{eVertexFormat::kR16G16_SNORM,         vk::Format::eR16G16Snorm},
            VertexFormatMap::Mapping{eVertexFormat::kR16G16_UINT,          vk::Format::eR16G16Uint},
            VertexFormatMap::Mapping{eVertexFormat::kR16G16_SINT,          vk::Format::eR16G16Sint},
            VertexFormatMap::Mapping{eVertexFormat::kR16G16_SFLOAT,        vk::Format::eR16G16Sfloat},

            VertexFormatMap::Mapping{eVertexFormat::kR16G16B16A16_UNORM,   vk::Format::eR16G16B16A16Unorm},
            VertexFormatMap::Mapping{eVertexFormat::kR16G16B16A16_SNORM,   vk::Format::eR16G16B16A16Snorm},
            VertexFormatMap::Mapping{eVertexFormat::kR16G16B16A16_UINT,    vk::Format::eR16G16B16A16Uint},
            VertexFormatMap::Mapping{eVertexFormat::kR16G16B16A16_SINT,    vk::Format::eR16G16B16A16Sint},
            VertexFormatMap::Mapping{eVertexFormat::kR16G16B16A16_SFLOAT,  vk::Format::eR16G16B16A16Sfloat},

            // 32-bit
            VertexFormatMap::Mapping{eVertexFormat::kR32_UINT,             vk::Format::eR32Uint},
            VertexFormatMap::Mapping{eVertexFormat::kR32_SINT,             vk::Format::eR32Sint},
            VertexFormatMap::Mapping{eVertexFormat::kR32_SFLOAT,           vk::Format::eR32Sfloat},

            VertexFormatMap::Mapping{eVertexFormat::kR32G32_UINT,          vk::Format::eR32G32Uint},
            VertexFormatMap::Mapping{eVertexFormat::kR32G32_SINT,          vk::Format::eR32G32Sint},
            VertexFormatMap::Mapping{eVertexFormat::kR32G32_SFLOAT,        vk::Format::eR32G32Sfloat},

            VertexFormatMap::Mapping{eVertexFormat::kR32G32B32_UINT,       vk::Format::eR32G32B32Uint},
            VertexFormatMap::Mapping{eVertexFormat::kR32G32B32_SINT,       vk::Format::eR32G32B32Sint},
            VertexFormatMap::Mapping{eVertexFormat::kR32G32B32_SFLOAT,     vk::Format::eR32G32B32Sfloat},

            VertexFormatMap::Mapping{eVertexFormat::kR32G32B32A32_UINT,    vk::Format::eR32G32B32A32Uint},
            VertexFormatMap::Mapping{eVertexFormat::kR32G32B32A32_SINT,    vk::Format::eR32G32B32A32Sint},
            VertexFormatMap::Mapping{eVertexFormat::kR32G32B32A32_SFLOAT,  vk::Format::eR32G32B32A32Sfloat},

            // Packed
            VertexFormatMap::Mapping{eVertexFormat::kA2B10G10R10_UNORM_PACK32, vk::Format::eA2B10G10R10UnormPack32},
            VertexFormatMap::Mapping{eVertexFormat::kA2B10G10R10_SNORM_PACK32, vk::Format::eA2B10G10R10SnormPack32},
            VertexFormatMap::Mapping{eVertexFormat::kA2B10G10R10_UINT_PACK32,  vk::Format::eA2B10G10R10UintPack32},
        }
    };

    using CompareOpMap = EnumMap<eCompareOperation, vk::CompareOp>;
    constexpr CompareOpMap VulkanCompareOpMap = {
        std::array{
            CompareOpMap::Mapping{eCompareOperation::kNever, vk::CompareOp::eNever},
            CompareOpMap::Mapping{eCompareOperation::kLess, vk::CompareOp::eLess},
            CompareOpMap::Mapping{eCompareOperation::kEqual, vk::CompareOp::eEqual},
            CompareOpMap::Mapping{eCompareOperation::kLessEqual, vk::CompareOp::eLessOrEqual},
            CompareOpMap::Mapping{eCompareOperation::kGreater, vk::CompareOp::eGreater},
            CompareOpMap::Mapping{eCompareOperation::kNotEqual, vk::CompareOp::eNotEqual},
            CompareOpMap::Mapping{eCompareOperation::kGreaterEqual, vk::CompareOp::eGreaterOrEqual},
            CompareOpMap::Mapping{eCompareOperation::kAlways, vk::CompareOp::eAlways},
        }
    };

    using CullModeMap = EnumMap<eCullMode, vk::CullModeFlagBits>;
    constexpr CullModeMap VulkanCullModeMap = {
        std::array{
            CullModeMap::Mapping{eCullMode::kNone, vk::CullModeFlagBits::eNone},
            CullModeMap::Mapping{eCullMode::kFront, vk::CullModeFlagBits::eFront},
            CullModeMap::Mapping{eCullMode::kBack, vk::CullModeFlagBits::eBack},
            CullModeMap::Mapping{eCullMode::kAll, vk::CullModeFlagBits::eFrontAndBack}
        }
    };

    using PolygonModeMap = EnumMap<ePolygonMode, vk::PolygonMode>;
    constexpr PolygonModeMap VulkanPolygonModeMap = {
        std::array{
            PolygonModeMap::Mapping{ePolygonMode::kFill, vk::PolygonMode::eFill},
            PolygonModeMap::Mapping{ePolygonMode::kLine, vk::PolygonMode::eLine},
            PolygonModeMap::Mapping{ePolygonMode::kPoint, vk::PolygonMode::ePoint}
        }
    };
    
    using PrimitiveTypeMap = EnumMap<ePrimitiveType, vk::PrimitiveTopology>;
    constexpr PrimitiveTypeMap VulkanPrimitiveTypeMap = {
        std::array{
            PrimitiveTypeMap::Mapping{ePrimitiveType::kPointList, vk::PrimitiveTopology::ePointList},
            PrimitiveTypeMap::Mapping{ePrimitiveType::kLineList, vk::PrimitiveTopology::eLineList},
            PrimitiveTypeMap::Mapping{ePrimitiveType::kLineStrip, vk::PrimitiveTopology::eLineStrip},
            PrimitiveTypeMap::Mapping{ePrimitiveType::kTriangleList, vk::PrimitiveTopology::eTriangleList},
            PrimitiveTypeMap::Mapping{ePrimitiveType::kTriangleStrip, vk::PrimitiveTopology::eTriangleStrip},
            PrimitiveTypeMap::Mapping{ePrimitiveType::kTriangleFan, vk::PrimitiveTopology::eTriangleFan}
        }
    };

    using AntiAliasModeMap = EnumMap<eAntiAliasingMode, vk::SampleCountFlagBits>;
    constexpr AntiAliasModeMap VulkanAntiAliasModeMap = {
        std::array{
            AntiAliasModeMap::Mapping{eAntiAliasingMode::kNone, vk::SampleCountFlagBits::e1},
            AntiAliasModeMap::Mapping{eAntiAliasingMode::kMSAA2x, vk::SampleCountFlagBits::e2},
            AntiAliasModeMap::Mapping{eAntiAliasingMode::kMSAA4x, vk::SampleCountFlagBits::e4},
            AntiAliasModeMap::Mapping{eAntiAliasingMode::kMSAA8x, vk::SampleCountFlagBits::e8},
        }
    };

    constexpr vk::ColorComponentFlags kColorWriteAll =
        vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG | vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA;

    using BlendModeMap = std::array<vk::PipelineColorBlendAttachmentState, enchantum::count<eBlendMode>>;
    constexpr BlendModeMap kBlendAttachments = {{
        // kOpaque: No blending
        vk::PipelineColorBlendAttachmentState(
            vk::False,
            vk::BlendFactor::eZero, vk::BlendFactor::eZero, vk::BlendOp::eAdd,
            vk::BlendFactor::eZero, vk::BlendFactor::eZero, vk::BlendOp::eAdd,
            kColorWriteAll
        ),
        // kAlphaBlend: RGB: SrcA + 1-SrcA, A: 1 + 1-SrcA
        vk::PipelineColorBlendAttachmentState(
            vk::True,
            vk::BlendFactor::eSrcAlpha, vk::BlendFactor::eOneMinusSrcAlpha, vk::BlendOp::eAdd,
            vk::BlendFactor::eOne, vk::BlendFactor::eOneMinusSrcAlpha, vk::BlendOp::eAdd,
            kColorWriteAll
        ),
        // kPremultipliedAlpha: RGBA: 1 + 1-SrcA
        vk::PipelineColorBlendAttachmentState(
            vk::True,
            vk::BlendFactor::eOne, vk::BlendFactor::eOneMinusSrcAlpha, vk::BlendOp::eAdd,
            vk::BlendFactor::eOne, vk::BlendFactor::eOneMinusSrcAlpha, vk::BlendOp::eAdd,
            kColorWriteAll
        ),
        // kAdditive: RGB: 1 + 1-SrcA, A: 0 + 1
        vk::PipelineColorBlendAttachmentState(
            vk::True,
            vk::BlendFactor::eOne, vk::BlendFactor::eOneMinusSrcAlpha, vk::BlendOp::eAdd,
            vk::BlendFactor::eZero, vk::BlendFactor::eOne, vk::BlendOp::eAdd,
            kColorWriteAll
        ),
        // kAdditivePremultiplied: RGBA: 1 + 1
        vk::PipelineColorBlendAttachmentState(
            vk::True,
            vk::BlendFactor::eOne, vk::BlendFactor::eOne, vk::BlendOp::eAdd,
            vk::BlendFactor::eOne, vk::BlendFactor::eOne, vk::BlendOp::eAdd,
            kColorWriteAll
        ),
        // kMultiply: RGB: DstRGB + 0, A: DstA + 0
        vk::PipelineColorBlendAttachmentState(
            vk::True,
            vk::BlendFactor::eDstColor, vk::BlendFactor::eZero, vk::BlendOp::eAdd,
            vk::BlendFactor::eDstAlpha, vk::BlendFactor::eZero, vk::BlendOp::eAdd,
            kColorWriteAll
        ),
        // kModulate: RGB: DstRGB + SrcRGB, A: DstA + SrcA
        vk::PipelineColorBlendAttachmentState(
            vk::True,
            vk::BlendFactor::eDstColor, vk::BlendFactor::eSrcColor, vk::BlendOp::eAdd,
            vk::BlendFactor::eDstAlpha, vk::BlendFactor::eSrcAlpha, vk::BlendOp::eAdd,
            kColorWriteAll
        ),
        // kScreen: RGB: 1 + 1-SrcRGB, A: 1 + 1-SrcA
        vk::PipelineColorBlendAttachmentState(
            vk::True,
            vk::BlendFactor::eOne, vk::BlendFactor::eOneMinusSrcColor, vk::BlendOp::eAdd,
            vk::BlendFactor::eOne, vk::BlendFactor::eOneMinusSrcAlpha, vk::BlendOp::eAdd,
            kColorWriteAll
        ),
        // kSubtractive: RGB: SrcA (reverse sub) 1, A: 0 + 1
        vk::PipelineColorBlendAttachmentState(
            vk::True,
            vk::BlendFactor::eSrcAlpha, vk::BlendFactor::eOne, vk::BlendOp::eReverseSubtract,
            vk::BlendFactor::eZero, vk::BlendFactor::eOne, vk::BlendOp::eAdd,
            kColorWriteAll
        )
    }};

    using StencilOpMap = EnumMap<eStencilOp, vk::StencilOp>;
    constexpr StencilOpMap VulkanStencilOpMap = {
        std::array{
            StencilOpMap::Mapping{eStencilOp::kKeep, vk::StencilOp::eKeep},
            StencilOpMap::Mapping{eStencilOp::kZero, vk::StencilOp::eZero},
            StencilOpMap::Mapping{eStencilOp::kReplace, vk::StencilOp::eReplace},
            StencilOpMap::Mapping{eStencilOp::kIncrementClamp, vk::StencilOp::eIncrementAndClamp},
            StencilOpMap::Mapping{eStencilOp::kDecrementClamp, vk::StencilOp::eDecrementAndClamp},
            StencilOpMap::Mapping{eStencilOp::kInvert, vk::StencilOp::eInvert},
            StencilOpMap::Mapping{eStencilOp::kIncrementWrap, vk::StencilOp::eIncrementAndWrap},
            StencilOpMap::Mapping{eStencilOp::kDecrementWrap, vk::StencilOp::eDecrementAndWrap},
        }
    };

    using FrontFaceMap = EnumMap<eFrontFace, vk::FrontFace>;
    constexpr FrontFaceMap VulkanFrontFaceMap = {
        std::array{
            FrontFaceMap::Mapping{eFrontFace::kClockwise, vk::FrontFace::eClockwise},
            FrontFaceMap::Mapping{eFrontFace::kCounterClockwise, vk::FrontFace::eCounterClockwise}
        }
    };

    constexpr vk::PipelineColorBlendAttachmentState GetBlendAttachment(eBlendMode mode) noexcept
    {
        return kBlendAttachments[static_cast<size_t>(mode)];
    }
}
