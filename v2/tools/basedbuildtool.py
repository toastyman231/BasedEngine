#!/usr/bin/env python3

import sys
from collections.abc import Callable
from pathlib import Path

import basedshadertool
import basedtexturetool
import build_arguments
import globals

import argparse
import shutil
import subprocess
import time

import ensure_tool_dependencies
from colorama import init as colorama_init

from tool_executor import Logger, ToolExecutor, ExecutionStatus


def HandleCopy(source: Path, dest: Path,
               progress_callback: Callable[[str, ExecutionStatus], None] | None = None,
               error_logger: Logger | None = None):
    if not source.is_file():
        if progress_callback:
            progress_callback(source.name, ExecutionStatus.SKIPPED)
        return False
    
    if progress_callback:
        progress_callback(source.name, ExecutionStatus.COPYING)
    
    dest.parent.mkdir(parents=True, exist_ok=True)
    
    try:
        if sys.platform == "win32":
            # Use robocopy on Windows
            cmd = ["robocopy", str(source.parent), str(dest.parent), source.name, "/mt"]
            subprocess.run(cmd, capture_output=True)
        else:
            # Use cp on Unix-like systems
            shutil.copy2(source, dest)
        
        if progress_callback:
            progress_callback(source.name, ExecutionStatus.COMPLETED)
        return True
    except Exception as e:
        if error_logger:
            error_logger.LogError(f"Failed to copy {source.name}: {str(e)}\n")
        if progress_callback:
            progress_callback(source.name, ExecutionStatus.FAILED)
        return False

def HandleFile(path: Path, source_path: Path, destination_path: Path, args: argparse.Namespace,
               progress_callback: Callable[[str, ExecutionStatus], None] | None = None,
               error_logger: Logger | None = None):
    # Shader source paths might include .h header files, we never need to process those
    # We also might as well skip all kinds of source files
    if path.suffix.lower() in [".h", ".hpp", ".c", ".cpp", ".cxx"]:
        return False

    # Try texture compression first
    handled = basedtexturetool.HandleTextureCompression(path, source_path, destination_path, args, progress_callback, error_logger)

    if not handled:
        handled = basedshadertool.HandleShaderCompile(path, source_path, destination_path, args, progress_callback, error_logger)

    # We don't want to ever copy shader source to the output directory, this prevents falling through to the copy step
    if not handled and path.suffix.lower() in [".slang", ".slang-module"]:
        return handled
    
    # If not a texture or shader, just copy it
    if not handled:
        dest = globals.MakeOutputPath(path, source_path, destination_path)
        handled = HandleCopy(path, dest, progress_callback, error_logger)
    
    return handled

def main():
    parser = argparse.ArgumentParser(
        description="Build tool for processing textures and copying assets",
        formatter_class=argparse.RawDescriptionHelpFormatter
    )
    
    build_arguments.AddBuildArguments(parser)
    basedtexturetool.AddBuildArguments(parser)
    basedshadertool.AddBuildArguments(parser)

    parser.add_argument("--override-name", default="",
                        help="Name to use when outputting baked assets")
    
    args = parser.parse_args()

    # Initialize colorama
    if args.ci:
        colorama_init(strip=True, convert=False)
    else:
        colorama_init()
    
    # Validate arguments
    basedtexturetool.ValidateArgs(args)

    source_path = build_arguments.GetSourcePath(args)

    icons = globals.Icons(args.ci)
    logger = Logger(source_path, icons)

    basedshadertool.SetupSlang(args, logger)

    destination_path = build_arguments.GetDestinationPath(args)

    # Build queue of paths to search
    paths_to_search = globals.GetSearchPaths(source_path)
    
    start_time = time.time()
    files_processed = 0
    
    # Collect all files to process
    all_files = globals.CollectAllProjectFiles(paths_to_search)

    executor = ToolExecutor(all_files, icons, logger, args.jobs, args.ci)
    executor.Execute(HandleFile, source_path, destination_path, args, None, logger)

    elapsed = time.time() - start_time
    minutes = int(elapsed // 60)
    seconds = int(elapsed % 60)
    milliseconds = int((elapsed % 1) * 1000)
    
    print(f"Processed {files_processed} files in {minutes}m:{seconds}s:{milliseconds}ms")

if __name__ == "__main__":
    basedtexturetool.ValidateCLI()
    basedshadertool.ValidateCLI()
    main()