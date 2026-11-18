#!/usr/bin/env python3
import multiprocessing
import subprocess
import sys
import time
import traceback
import argparse
from pathlib import Path
from typing import Callable

import build_arguments
import globals

import ensure_tool_dependencies
from PIL import Image
from colorama import init as colorama_init
from colorama import Fore
from colorama import Style

from tool_executor import Logger, ToolExecutor, ExecutionStatus

COMPRESSONATOR_CLI  = globals.ENGINE_DIR / "tools" / "bin" / globals.GetOSDir() / "compressonator" / "compressonatorcli{}".format(globals.GetOSExtension())
KTX_CLI             = globals.ENGINE_DIR / "tools" / "bin" / globals.GetOSDir() / "ktx" / "ktx{}".format(globals.GetOSExtension())

def IsNormalMap(path, normal_identifiers):
    filename = path.name.lower()

    identifiers = normal_identifiers if normal_identifiers else ["normal"]

    for identifier in identifiers:
        if identifier.lower() in filename:
            return True

    return False


def GetCompressonatorFormat(path, is_normal, channels, target):
    """Get the compression format for Compressonator"""
    if target == "ios":
        return "PVRTC1_4"
    elif target == "android":
        return "ETC2_RGBA"
    elif target == "web":
        return "BC3"
    else:  # desktop or legacy-desktop
        if is_normal:
            return "BC3" if target == "legacy-desktop" else "BC5"
        elif channels == 1:
            return "BC4"
        else:
            return "BC3" if target == "legacy-desktop" else "BC7"


def PrepareNormalMap(image):
    """Prepare normal map by copying G channel to A channel"""
    img_array = image.convert("RGBA")
    pixels = img_array.load()
    width, height = img_array.size

    for y in range(height):
        for x in range(width):
            r, g, b, a = pixels[x, y]
            # Copy G channel to A channel for BC5 compression
            pixels[x, y] = (r, g, b, g)

    return img_array

def HandleTextureCompression(path: Path, source_path: Path, destination_path: Path, args: argparse.Namespace,
                             progress_callback: Callable[[str, ExecutionStatus], None] | None = None,
                             error_logger: Logger | None = None):
    if not path.is_file() or ".ico" in path.name.lower():
        return False

    wrote_successfully = False

    output_path = globals.MakeOutputPath(path, source_path, destination_path, ".ktx2")
    original_path = path

    # Skip if up to date
    if not args.force_textures and output_path.exists():
        if path.stat().st_mtime < output_path.stat().st_mtime:
            if progress_callback:
                progress_callback(path.name, ExecutionStatus.SKIPPED)
            return True

    texture_is_normal_map = IsNormalMap(path, args.normal_identifiers)

    try:
        # Load image with PIL to get info
        # Suppress PIL warnings for non-image files
        import warnings
        with warnings.catch_warnings():
            warnings.simplefilter("ignore")
            try:
                img = Image.open(path)
                img.load()  # Force load to trigger any errors
                if path.suffix.lower() in [".jpg", ".jpeg"]:
                    # Some JPEGs fail in CLI; convert to PNG without changing channels
                    temp_path = path.with_suffix(".tmp.png")
                    img.save(temp_path)
                    path = temp_path
            except Exception:
                # Not an image file, skip silently
                return False

        if progress_callback:
            progress_callback(path.name, ExecutionStatus.COMPRESSING)

        # Determine channels
        if img.mode == 'L':
            channels = 1
        elif img.mode == 'RGB':
            channels = 3
        else:
            channels = 4

        # Get compression format
        compression_format = GetCompressonatorFormat(path, texture_is_normal_map, channels, args.target)

        # Create output directory
        output_path.parent.mkdir(parents=True, exist_ok=True)

        # Build Compressonator command
        cmd = [str(COMPRESSONATOR_CLI)]

        # Input file
        cmd.extend([str(path.resolve())])

        # Output file
        cmd.extend([str(output_path.resolve())])

        # Compression format
        if not args.no_transcode:
            cmd.extend(["-fd", compression_format])

        # Quality setting
        cmd.extend(["-Quality", str(args.quality)])

        # Mipmap generation
        if not args.no_mips:
            # Generate all mipmaps now during compression
            cmd.extend(["-mipsize", "4"])  # Generate down to 1x1

        # Use GPU encoding for massive speedup
        cmd.extend(["-EncodeWith", "GPU"])

        # Output format as KTX2
        cmd.extend(["-UseGPUDecompress"])  # Use GPU decompression path

        # Let Compressonator use optimal thread count
        num_threads = multiprocessing.cpu_count()
        cmd.extend(["-NumThreads", str(num_threads)])

        # Run Compressonator
        result = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8")

        if original_path != path and path.exists():
            path.unlink()

        if result.returncode != 0:
            if error_logger:
                error_logger.LogError(f"Failed to compress {path.name}:\n"
                             f"  Command: {' '.join(cmd)}\n"
                             f"  Return code: {result.returncode}\n"
                             f"  Stdout: {result.stdout}\n"
                             f"  Stderr: {result.stderr}\n")
            if progress_callback:
                progress_callback(path.name, ExecutionStatus.FAILED)
            return False

        # Check if output file was actually created
        if not output_path.exists():
            if error_logger:
                error_logger.LogError(f"Output file {output_path.name} was not created for {path.name}\n")
            if progress_callback:
                progress_callback(path.name, ExecutionStatus.FAILED)
            return False

        wrote_successfully = True

        # Apply zstandard compression if requested using ktx tool
        if not args.no_deflate and output_path.exists():
            deflate_cmd = [str(KTX_CLI), "deflate", "--zstd", str(args.deflate_level),
                           str(output_path), str(output_path)]
            deflate_result = subprocess.run(deflate_cmd, capture_output=True, text=True, encoding="utf-8")
            if deflate_result.returncode != 0:
                if error_logger:
                    error_logger.LogError(f"Failed to deflate {output_path.name}:\n"
                                 f"  Command: {' '.join(deflate_cmd)}\n"
                                 f"  Return code: {deflate_result.returncode}\n"
                                 f"  Stderr: {deflate_result.stderr}\n")
                if progress_callback:
                    progress_callback(path.name, ExecutionStatus.FAILED)

        if progress_callback:
            progress_callback(path.name, ExecutionStatus.COMPLETED)

        return True

    except Exception as e:
        if error_logger:
            error_logger.LogError(f"Exception while processing {path.name}: {str(e)}\n       Path checked: {str(path)}\n")
            error_logger.LogError(f"{traceback.format_exc()}")
        # Silent failure for non-image files
        return wrote_successfully

def AddBuildArguments(parser: argparse.ArgumentParser):
    parser.add_argument("-q", "--quality", type=float, default=0,
                        help="Compression quality. Value between 0 and 1 where 0 = Fastest, 1 = Slowest")
    parser.add_argument("-l", "--deflate-level", type=int, default=10,
                        help="Zstandard supercompression level. Range: 1-22")
    # Single character flags above, full word flags below
    parser.add_argument("--no-mips", action="store_true",
                        help="Disable automatic mip generation")
    parser.add_argument("--no-transcode", action="store_true",
                        help="Prevent transcoding into GPU-specific formats")
    parser.add_argument("--no-deflate", action="store_true",
                        help="Disable Zstandard supercompression")
    parser.add_argument("--force-textures", action="store_true",
                        help="Force build all textures, even if they're up to date")
    parser.add_argument("--normal-identifiers", nargs="+", default=None,
                        help="Strings to identify normal maps (default: normal)")

def ValidateArgs(args: argparse.Namespace):
    if args.quality < 0 or args.quality > 1:
        print("Quality level must be between 0 and 1", file=sys.stderr)
        sys.exit(1)

    if args.deflate_level < 1 or args.deflate_level > 22:
        print("Deflate level must be between 1 and 22", file=sys.stderr)
        sys.exit(1)

def ValidateCLI():
    if not COMPRESSONATOR_CLI.exists():
        print(
            f"{Fore.RED}Error:{Style.RESET_ALL} "
            f"Compressonator CLI not found at:\n  {COMPRESSONATOR_CLI}"
        )
        sys.exit(1)
    if not KTX_CLI.exists():
        print(
            f"{Fore.RED}Error:{Style.RESET_ALL} "
            f"KTX CLI not found at:\n  {KTX_CLI}"
        )
        sys.exit(1)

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

    # Validate arguments
    ValidateArgs(args)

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
    executor.Execute(HandleTextureCompression, source_path, destination_path, args, None, logger)

    elapsed = time.time() - start_time
    minutes = int(elapsed // 60)
    seconds = int(elapsed % 60)
    milliseconds = int((elapsed % 1) * 1000)

    print(f"Processed {files_processed} files in {minutes}m:{seconds}s:{milliseconds}ms")

if __name__ == "__main__":
    main()