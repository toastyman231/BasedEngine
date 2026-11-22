project "BasedShaderTool"
    kind "ConsoleApp"
    language "C++"
    cppdialect "C++20"
    staticruntime "off"

    location "../../Intermediate"
    targetdir("../bin/%{cfg.system}/based")
    objdir("../../Intermediate/bin-obj/%{cfg.system}/based")

    links
    {
        "slang",
        "msgpack-c",
        "yaml-cpp",
        "reflect-cpp"
    }

    libdirs
    {
        "lib"
    }

    files
    {
        "src/**.h",
        "src/**.hpp",
        "src/**.c",
        "src/**.cpp"
    }

    if VULKAN_SDK_VER == nil then
        premake.error("Error: No VULKAN_SDK_VER is set in your premake5 config!")
    end

    -- We need the Slang API, part of the VulkanSDK, regardless of if we're actually using Vulkan
    includedirs
    {
        "../../based/include",
        "../../external/Private/VulkanSDK/" .. VULKAN_SDK_VER .. "/Include",
        "../../external/Private/reflect-cpp/include",
        "../../external/Private/msgpack-c/include",
        "../../external/Private/yaml-cpp/include",
        "../../external/Public",
    }

    defines
    {
        "YAML_CPP_STATIC_DEFINE"
    }

    filter "configurations:Debug*"
        runtime "Debug"
        editandcontinue "off"
        symbols "on"
        optimize "debug"
    filter {}

    filter "configurations:Release*"
        fatalwarnings "All"
        runtime "Release"
        symbols "off"
        optimize "on"
    filter {}