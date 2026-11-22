#pragma once

#include "Pipeline.h"
#include "based/core/BasedTypes.h"

namespace based
{
    static constexpr uint32 kShaderReflectionVersion = 1;
    
    struct ShaderFileHeader final
    {
        std::array<uint8, 8> magic = {'B', 'S', 'H', 'A', 'D', 'E', 'R', '!'};
    };

    enum class eUniformValueKind
    {
        kScalar,
        kVector,
        kMatrix,
        kStruct,
        kPointer,
        kArray,
        kConstantBuffer,
        kSampler,
        kResource
    };

    struct ShaderUniformType final
    {
        std::string m_strName;
        std::string m_strTypeName;
        std::vector<ShaderUniformType> m_vFields;
        uint32 m_nSize;
        uint32 m_nAlignment;
        uint32 m_nOffset; // Relative to parent
        uint32 m_nElementCount;  // Arrays only
        uint32 m_nElementStride; // Arrays only
        uint32 m_nResourceShape;
        uint32 m_nResourceAccess;
        eUniformValueKind m_nKind;
        bool m_bResourceArray; // Is this a Texture2DArray, NOT a Texture2D[]
    };

    struct ShaderEntryPoint final
    {
        ShaderUniformType m_UniformDataType;
        std::string m_strName;
        std::array<uint64, 3> m_ThreadGroupSize; // Compute only
        eShaderStage m_nStage;
    };

    struct ShaderReflection final
    {
        uint32 m_version = kShaderReflectionVersion;
        std::vector<ShaderEntryPoint> m_vEntryPoints;
        std::vector<ShaderUniformType> m_vBindings;
    };

    struct ShaderFile final
    {
        ShaderFileHeader m_Header;
        rfl::Bytestring m_Bytecode;
        ShaderReflection m_Reflection;
    };
}
