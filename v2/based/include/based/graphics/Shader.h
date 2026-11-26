#pragma once

#include "GraphicsPlatformDefines.h"
#include "ShaderReflection.h"

namespace based
{
    class Shader final : public NonCopyable
    {
        friend class ResourceManager;
    public:
        static constexpr bool IsResource = true;

        UUID GetUUID() const { return m_nUUID; }
        const std::string& GetPathString() const { return m_strPath; }
        std::string_view GetPath() const { return m_strPath; }

        const PlatformShader& GetPlatformShader() const { return m_PlatformShader; }
        const ShaderReflection& GetShaderReflection() const { return m_Reflection; }

        bool operator==(const Shader& other) const noexcept { return m_nUUID == other.m_nUUID; }

    private:
        Shader() = delete;
        Shader(std::string_view strPath) : m_strPath(strPath) {}
        ~Shader() = default;

        bool Initialize(std::span<uint8> data)
        {
            new(&m_PlatformShader) PlatformShader(data, m_Reflection);
            m_bInitialized = m_PlatformShader.IsProperlyInitialized();
            return m_bInitialized;
        }

        PlatformShader m_PlatformShader; // Keep this as the first member
        std::string m_strPath = "UNINITIALIZED SHADER"; // Not a char array because I don't want to cap paths at a specific size
        UUID m_nUUID;
        ShaderReflection m_Reflection;
        bool m_bInitialized = false;
    };
}
