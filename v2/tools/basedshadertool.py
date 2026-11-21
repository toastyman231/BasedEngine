#!/usr/bin/env python3
import argparse
import subprocess
import time
import traceback
from pathlib import Path
from typing import Callable

import build_arguments
import ensure_tool_dependencies
from colorama import init as colorama_init
from colorama import Fore
from colorama import Style
import slangpy as spy

import globals

from tool_executor import Logger, ToolExecutor, ExecutionStatus

SLANG_CLI = globals.ENGINE_DIR / "tools" / "bin" / globals.GetOSDir() / "slang" / "slangc{}".format(globals.GetOSExtension())
SHADER_TARGET_EXTENSIONS = {
    "spirv": ".spv",
    "dxil": ".dxil",
    "dxbc": ".dxbc",
    "hlsl": ".hlsl",
    "glsl": ".glsl",
    "wgsl": ".wgsl",
    "metal": ".metal",
    "cpp": ".cpp"
}
DEVICE: spy.Device | None = None
SESSION: spy.SlangSession | None = None
SHADER_PLATFORM_DEFINES = {
    "desktop": {
        "BASED_USE_BUFFER_DEVICE_ADDRESS": ""
    },
    "legacy-desktop": {
        "BASED_USE_BUFFER_DEVICE_ADDRESS": ""
    },
    "android": {
        "BASED_USE_BUFFER_DEVICE_ADDRESS": ""
    }
}

def GetPlatformShaderTarget(args: argparse.Namespace, error_logger: Logger | None = None, override: str = None):
    # Can use the override to do DX12 shaders on desktop
    if args.target == "desktop" or args.target == "legacy-desktop":
        return override if override else "spirv"
    elif args.target == "web":
        return "wgsl"
    elif args.target == "ios":
        return "metal"
    elif args.target == "android":
        return "spirv"
    else:
        if error_logger:
            error_logger.LogError(f"Exception while getting shader target for platform {args.target} - Platform does not have a backend defined!")
        return ""

def GetPlatformDeviceType(args: argparse.Namespace, error_logger: Logger | None = None, override: spy.DeviceType = None) -> spy.DeviceType:
    # Can use the override to do DX12 shaders on desktop
    if args.target == "desktop" or args.target == "legacy-desktop":
        return override if override else spy.DeviceType.vulkan
    elif args.target == "web":
        return spy.DeviceType.wgpu
    elif args.target == "ios":
        return spy.DeviceType.metal
    elif args.target == "android":
        return spy.DeviceType.vulkan
    else:
        if error_logger:
            error_logger.LogError(
                f"Exception while getting shader target for platform {args.target} - Platform does not have a backend defined!")
        return spy.DeviceType.automatic

def WriteShaderReflection(path: Path, source_path: Path, destination_path: Path, args: argparse.Namespace,
                        progress_callback: Callable[[str, ExecutionStatus], None] | None = None,
                        error_logger: Logger | None = None) -> bool:
    if SESSION is None:
        if error_logger:
            error_logger.LogError("ERROR: Slang Session was not initialized!")
        return False

    wrote_successfully = False

    module = SESSION.load_module(str(path))
    layout = module.layout
    entry_points = module.entry_points

    for ep in entry_points:
        func = layout.find_function_by_name(ep.name)
        if func is None:
            continue

        attrs = [
            func.get_user_attribute_by_index(i)
            for i in range(func.get_user_attribute_count())
        ]

        for attr in attrs:
            print(f"Attribute: {attr}\n")
            # TODO: Make sure the type given is a real type, then output the data!

    return wrote_successfully

def HandleShaderCompile(path: Path, source_path: Path, destination_path: Path, args: argparse.Namespace,
                        progress_callback: Callable[[str, ExecutionStatus], None] | None = None,
                        error_logger: Logger | None = None):
    if not path.is_file() or ".slang" not in path.name.lower():
        return False

    wrote_successfully = False

    output_file = globals.MakeOutputPath(path, source_path, destination_path, SHADER_TARGET_EXTENSIONS[GetPlatformShaderTarget(args, error_logger)])
    output_dir = output_file.parent

    if not args.force_shaders and output_file.exists():
        if path.stat().st_mtime < output_file.stat().st_mtime:
            if progress_callback:
                progress_callback(path.name, ExecutionStatus.SKIPPED)
            return True

    try:
        if progress_callback:
            progress_callback(path.name, ExecutionStatus.COMPILING)

        output_dir.mkdir(parents=True, exist_ok=True)

        shader_target = GetPlatformShaderTarget(args, error_logger)
        cmd = [str(SLANG_CLI)]
        # TODO: Figure out if the file needs to be output as a slang-module, and cache modules that are up to date
        # To solve compile twice problem, maybe compile everything to slang-module first, use that for reflection,
        # then compile slang-module to spv
        cmd.extend([str(path), "-target", str(shader_target), "-o", str(output_file)])

        if shader_target == "spirv":
            cmd.extend(["-fvk-use-entrypoint-name"])
        if args.target in SHADER_PLATFORM_DEFINES.keys():
            for define, value in SHADER_PLATFORM_DEFINES[args.target].items():
                if value != "" and value is not None:
                    cmd.extend([f"-D{define}={value}"])
                else:
                    cmd.extend([f"-D{define}"])

        result = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8")

        if result.returncode != 0:
            if error_logger:
                error_logger.LogError(f"Failed to compile {path.name}:\n"
                             f"  Command: {' '.join(cmd)}\n"
                             f"  Return Code: {result.returncode}\n"
                             f"  Stdout: {result.stdout}\n"
                             f"  Stderr: {result.stderr}\n")
            if progress_callback:
                progress_callback(path.name, ExecutionStatus.FAILED)
            return False

        if not output_file.exists():
            if error_logger:
                error_logger.LogError(f"Output file {output_file.name} was not created for {path.name}\n")
            if progress_callback:
                progress_callback(path.name, ExecutionStatus.FAILED)
            return False

        wrote_successfully = True

        if progress_callback:
            progress_callback(path.name, ExecutionStatus.COMPLETED)

        wrote_successfully = WriteShaderReflection(path, source_path, destination_path, args, progress_callback, error_logger)

        return wrote_successfully

    except Exception as e:
        if error_logger:
            error_logger.LogError(f"Exception while processing {path.name}: {str(e)}\n       Path checked: {str(path)}\n")
            error_logger.LogError(f"{traceback.format_exc()}")
        return wrote_successfully

def AddBuildArguments(parser: argparse.ArgumentParser):
    parser.add_argument("--shader-args", nargs="+", default=None,
                        help="Specify args to pass to Slangc, remember to add -- before your args.")
    parser.add_argument("--force-shaders", action="store_true",
                        help="Force build all shaders, even if they're up to date")

def ValidateCLI():
    if not SLANG_CLI.exists():
        print(
            f"{Fore.RED}Error:{Style.RESET_ALL} "
            f"Slang CLI not found at:\n  {SLANG_CLI}"
        )

def SetupSlang(args: argparse.Namespace, logger: Logger | None = None):
    global SESSION, DEVICE
    if SESSION or DEVICE is not None:
        if logger:
            logger.LogError("Error: Trying to initialize SlangPy Device/Session twice!\n")
        return
    options = spy.SlangCompilerOptions()
    options.defines = SHADER_PLATFORM_DEFINES[args.target]
    DEVICE = spy.Device(GetPlatformDeviceType(args, logger))
    SESSION = spy.create_slang_session(compiler_options=options)

def main():
    parser = argparse.ArgumentParser(
        description="Build tool for processing textures",
        formatter_class=argparse.RawDescriptionHelpFormatter
    )
    build_arguments.AddBuildArguments(parser)
    AddBuildArguments(parser)

    parser.add_argument("-f", "--files", nargs="*", default=None, type=Path,
                        help="Files to process")

    args = parser.parse_args()

    # Initialize colorama
    if args.ci:
        colorama_init(strip=True, convert=False)
    else:
        colorama_init()

    source_path = build_arguments.GetSourcePath(args)

    icons = globals.Icons(args.ci)
    logger = Logger(source_path, icons)

    # Initialize Slang
    SetupSlang(args, logger)

    destination_path = build_arguments.GetDestinationPath(args)

    # Build queue of paths to search
    paths_to_search = globals.GetSearchPaths(source_path)

    start_time = time.time()
    files_processed = 0

    # Collect all files to process
    all_files = args.files if args.files else globals.CollectAllProjectFiles(paths_to_search)

    executor = ToolExecutor(all_files, icons, logger, args.jobs, args.ci)
    executor.Execute(HandleShaderCompile, source_path, destination_path, args, None, logger)

    elapsed = time.time() - start_time
    minutes = int(elapsed // 60)
    seconds = int(elapsed % 60)
    milliseconds = int((elapsed % 1) * 1000)

    print(f"Processed {files_processed} files in {minutes}m:{seconds}s:{milliseconds}ms")

if __name__ == "__main__":
    main()