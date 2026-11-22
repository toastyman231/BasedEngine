project "Sandbox"
    kind "ConsoleApp"
    language "C++"
    cppdialect "C++20"
    staticruntime "off"

    location "Intermediate"
    targetdir(tdir)
    debugdir(tdir)
    objdir(odir)

    filter {"system:windows or macosx", "configurations:Release*"}
        kind "WindowedApp"
    filter {}

    links
    {
        "based",
    }

    PROJ_DIR = path.getabsolute(".")
    POSTBUILD_DIR = path.getabsolute("bin-obj/%{cfg.system}/%{cfg.buildcfg}/%{prj.name}")
    OUTPUT_DIR = path.getabsolute("bin/%{cfg.system}/%{cfg.buildcfg}/%{prj.name}")
    JS_OUTPUT = path.getabsolute(tdir .. "/%{cfg.buildtarget.basename}.js")

    uses 
    {
        "based",
    }

    files 
    {
        "src/**.h",
        "src/**.cpp"
    }

    fatalwarnings "All"

    -- TODO: This should be handled differently for a project outside the engine dir

    local build_tool = path.getabsolute("../tools/basedbuildtool.py")
    build_tool = build_tool:gsub("\\", "/")

    local python_cmd = GetPythonCommand() .. " "

    postbuildcommands
    {
        python_cmd .. build_tool .. " -i " .. PROJ_DIR .. " -c %{cfg.buildcfg} -q 0.05 --ci --shader-args -cache Intermediate/Modules",
    }

    filter "system:emscripten"
        local postbuild_dir = POSTBUILD_DIR
        postbuild_dir = postbuild_dir:gsub("\\", "/")

        os.mkdir(postbuild_dir)

        local launch_tool = path.getabsolute("../tools/launch_web.py")
        launch_tool = launch_tool:gsub("\\", "/")

        local output_dir = OUTPUT_DIR
        output_dir = output_dir:gsub("\\", "/")

        local patch_tool = path.getabsolute("../tools/patch_js.py")
        patch_tool = patch_tool:gsub("\\", "/")

        local js_output = JS_OUTPUT
        js_output = js_output:gsub("\\", "/")

        postbuildcommands
        {
            python_cmd .. launch_tool .. " " .. output_dir,
            python_cmd .. patch_tool .. " " .. js_output
        }
    filter{}