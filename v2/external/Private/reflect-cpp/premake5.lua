project "reflect-cpp"
    kind "StaticLib"
    language "C++"
    cppdialect "C++20"
    location "Intermediate"
    targetdir(tdir)
    objdir(odir)

    files 
    {
        "include/**.h",
        "include/**.hpp",
        "src/reflectcpp.cpp",
        "src/rfl/Generic.cpp",
        "src/rfl/generic/**.cpp",
        "src/rfl/internal/**.cpp",
        "src/rfl/parsing/**.cpp",
        "src/rfl/msgpack/**.cpp",
        "src/rfl/yaml/**.cpp",
        "src/reflectcpp_msgpack.cpp",
        "src/reflectcpp_yaml.cpp"
    }

    includedirs
    {
        "include",
        "include/thirdparty",
        "../yaml-cpp/include",
        "../msgpack-c/include"
    }

    defines
    {
        "REFLECTCPP_MSGPACK=ON",
        "REFLECTCPP_YAML=ON",
        "YAML_CPP_STATIC_DEFINE"
    }

    enablepch "off"

    filter "system:windows"
        systemversion "latest"
        defines
        {
            "_CRT_SECURE_NO_WARNINGS",
            "WIN32_LEAN_AND_MEAN",
            "NOMINMAX",
        }
    filter {}

    filter "system:linux or macosx"
        pic "On"
        systemversion "latest"
    filter {}

    filter "configurations:Debug*"
        runtime "Debug"
        symbols "on"
        targetsuffix "_d"
    filter {}

    filter "configurations:Development*"
        runtime "Release"
        symbols "on"
        optimize "on"
        targetsuffix "_dev"
    filter {}

    filter "configurations:Release*"
        runtime "Release"
        optimize "on"
    filter {}