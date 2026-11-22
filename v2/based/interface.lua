project "EngineInterface"
    kind "None"

    local function getHomePath()
        if os.host() == "windows" then
            local localAppData = os.getenv("LOCALAPPDATA")
            if localAppData and localAppData ~= "" then
                return path.getabsolute(localAppData)
            end
            -- Fallback safety layer if environment variable is missing
            local userProfile = os.getenv("USERPROFILE")
            if userProfile and userProfile ~= "" then
                return path.getabsolute(localAppData)
            end
            return nil, "LOCALAPPDATA and USERPROFILE are both unset; cannot locate home directory!"
        else
            -- Linux (and anything else POSIX-y premake reports as not "windows")
            local home = os.getenv("HOME")
            if not home or home == "" then
                return nil, "HOME is unset; cannot locate home directory!"
            end
            return path.getabsolute(home)
        end
    end

    local HOME_DIR, ERR = getHomePath()
    if not HOME_DIR then
        premake.error("Error: " .. ERR)
    end

    include(path.join(HOME_DIR, "BasedEngine/utils.lua"))

    usage "INTERFACE"
        links
        {
            "jolt",
            "tlsf",
            "assimp",
            "freetype",
            "ktx-software",
            "msgpack-c",
            "reflect-cpp",
            "rmlui",
            "spdlog",
            "tracy",
            "yaml-cpp"
        }

        filter {"system:windows", "configurations:*"}
            systemversion "latest"

            links
            {
                "Winmm",     -- Fixes timeBeginPeriod / timeEndPeriod
                "Setupapi",  -- Fixes SetupDiGetClassDevsA / SetupDiGetDeviceInstanceIdA
                "Version",   -- Required for SDL Windows version checks
                "Imm32"      -- Required for SDL Input Method Editor (IME) support
            }

            --files { "resources.rc", "Assets/**.ico" }
            --vpaths { ['Assets/*'] = { '*.rc', '**.ico' } }
        filter {}

        -- Graphics API
        filter "system:windows or linux or android"
            if VULKAN_SDK_VER == nil then
                premake.error("Error: No VULKAN_SDK_VER is set in your premake5 config!")
            end
            includedirs
            {
                "../external/Private/VulkanSDK/" .. VULKAN_SDK_VER .. "/Include",
            }

            defines
            {
                "BASED_USE_VULKAN",
                "VULKAN_HPP_DISPATCH_LOADER_DYNAMIC=1",
                "VK_NO_PROTOTYPES"
            }
        filter {}

        local function align_to_64k(value)
            return math.floor((value + 65535) / 65536) * 65536
        end

        local stack_size = 1 * 1024 * 1024

        local initial_mem = align_to_64k(2 * stack_size) -- We need SOME initial memory or we crash.
        local max_mem = 17179869184 -- This is the max that emscripten will even allow

        filter { "system:windows or macosx or linux", "not platforms:Web" }
            libdirs { "../external/Private/sdl3/build-%{cfg.system}/%{cfg.buildcfg:find('^Debug') and 'Debug' or (cfg.buildcfg:find('^Development') and 'RelWithDebInfo' or 'Release')}" }
            links { "%{(cfg.system == 'windows') and 'SDL3-static' or 'SDL3'}" }
        filter {}

        filter "system:emscripten"
            defines 
            {
                "SKIP_AVAILABLE_MEMORY_CHECK"
            }
            linkoptions 
            {
                path.getabsolute("../external/Private/sdl3/build-emscripten/libSDL3.a"),
                "-sUSE_SDL=3",
                "-sALLOW_MEMORY_GROWTH=1",
                "-sASYNCIFY",
                "-sSTACK_SIZE=" .. stack_size,
                "-sINITIAL_MEMORY=" .. initial_mem,
                "-sMAXIMUM_MEMORY=" .. max_mem
            }
        filter {}

        filter { "system:emscripten", "configurations:Debug* or Development*" }
            linkoptions
            {
                "-g2" -- Required for debug stacks
            }
        filter {}

    usage "PUBLIC"
        includedirs
        {
            "include",
            "shaders",
            EXTERNALS_DIR_PUBLIC,
            EXTERNALS_DIR_PRIVATE .. "spdlog/include",
            EXTERNALS_DIR_PRIVATE .. "reflect-cpp/include",
            EXTERNALS_DIR_PRIVATE .. "msgpack-c/include",
            EXTERNALS_DIR_PRIVATE .. "yaml-cpp/include",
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
            targetsuffix "_d"
        filter {}

        filter "configurations:Development*"
            runtime "Release"
            editandcontinue "off"
            optimize "on"
            symbols "on"
            targetsuffix "_dev"
        filter {}

        filter "configurations:Release*"
            fatalwarnings "All"
            runtime "Release"
            symbols "off"
            optimize "on"
        filter {}