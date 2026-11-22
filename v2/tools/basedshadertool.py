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

SHADER_TOOL_CLI = globals.ENGINE_DIR / "tools" / "bin" / globals.GetOSDir() / "based" / f"BasedShaderTool{globals.GetOSExtension()}"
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


def HandleShaderCompile(path: Path, source_path: Path, destination_path: Path, args: argparse.Namespace,
                        progress_callback: Callable[[str, ExecutionStatus], None] | None = None,
                        error_logger: Logger | None = None):
    if not path.is_file() or ".slang" not in path.name.lower():
        return False

    wrote_successfully = False

    output_file = globals.MakeOutputPath(path, source_path, destination_path, ".bshdr")
    output_dir = output_file.parent

    # Get this file's cache path, if any, so we can check if it was created later
    cache_file: Path | None = None
    if (args.shader_args is not None) and ("-cache" or "--cache" in args.shader_args):
        cache_arg = next((args.shader_args[i + 1] for i, arg in enumerate(args.shader_args[:-1])
                          if arg in ("-cache", "--cache")), None)
        if cache_arg:
            cache_file = Path(cache_arg) / output_file.with_suffix(".slang-module").name

    if not args.force_shaders and (output_file.exists() or cache_file.exists()):
        if output_file.exists() and path.stat().st_mtime < output_file.stat().st_mtime:
            if progress_callback:
                progress_callback(path.name, ExecutionStatus.SKIPPED)
            return True
        if cache_file.exists() and path.stat().st_mtime < cache_file.stat().st_mtime:
            if progress_callback:
                progress_callback(path.name, ExecutionStatus.SKIPPED)
            return True

    try:
        if progress_callback:
            progress_callback(path.name, ExecutionStatus.COMPILING)

        output_dir.mkdir(parents=True, exist_ok=True)

        cmd = [str(SHADER_TOOL_CLI)]
        cmd.extend(["-i", str(path), "-c", args.target, "-o", str(output_file)])
        if args.target in SHADER_PLATFORM_DEFINES.keys():
            for define, value in SHADER_PLATFORM_DEFINES[args.target].items():
                if value != "" and value is not None:
                    cmd.extend(["-define", f"{define}={value}"])
                else:
                    cmd.extend(["-define", f"{define}"])
        if args.shader_args is not None:
            cmd.extend(args.shader_args)

        result = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8")

        # Return code 69 indicates that compilation was successful, but we won't find the output file we're looking for
        # because it was written somewhere else (cached .slang-module)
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

        if not output_file.exists() and (not cache_file or not cache_file.exists()):
            if error_logger:
                error_logger.LogError(f"Output file {output_file.name} was not created for {path.name}\n")
                if cache_file:
                    error_logger.LogError(f"Also no cache file found at {cache_file}\n")
            if progress_callback:
                progress_callback(path.name, ExecutionStatus.FAILED)
            return False

        wrote_successfully = True

        if progress_callback:
            progress_callback(path.name, ExecutionStatus.COMPLETED)

        return wrote_successfully

    except Exception as e:
        if error_logger:
            error_logger.LogError(f"Exception while processing {path.name}: {str(e)}\n       Path checked: {str(path)}\n")
            error_logger.LogError(f"{traceback.format_exc()}")
        return wrote_successfully

def AddBuildArguments(parser: argparse.ArgumentParser):
    parser.add_argument("--shader-args", nargs=argparse.REMAINDER, default=None,
                        help="Specify args to pass to BasedShaderTool. All remaining args will parsed into this.")
    parser.add_argument("--force-shaders", action="store_true",
                        help="Force build all shaders, even if they're up to date")

def ValidateCLI():
    if not SHADER_TOOL_CLI.exists():
        print(
            f"{Fore.RED}Error:{Style.RESET_ALL} "
            f"Slang CLI not found at:\n  {SHADER_TOOL_CLI}"
        )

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