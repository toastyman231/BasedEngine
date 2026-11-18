#!/usr/bin/env python3
import sys
import argparse
from pathlib import Path

import globals

if __name__ == "__main__":
    print("ERROR: Do not call build_arguments from the command line! It is meant to be invoked from other scripts!")
    sys.exit(1)

# Define arguments that may be used by any of the build tools
def AddBuildArguments(parser: argparse.ArgumentParser):
    parser.add_argument("-i", "--input", required=True, help="Root directory of the project to build")
    parser.add_argument("-c", "--config", default="DevelopmentEditor",
                        choices=["DebugEditor", "DebugGame", "DevelopmentEditor", "DevelopmentGame", "ReleaseEditor",
                                 "ReleaseGame"],
                        help="Debug or Release configuration")
    parser.add_argument("-t", "--target", default="desktop",
                        choices=["desktop", "legacy-desktop", "web", "ios", "android"],
                        help="Target platform for texture compression and shader compilation")
    parser.add_argument("-j", "--jobs", type=int, default=8,
                        help="Number of parallel compression jobs (default: 8, GPU encoding allows more parallelism)")
    parser.add_argument("--ci", action="store_true",
                        help="Run in CI / build-system mode (no colors, no unicode, no cursor control)")

def GetSourcePath(args: argparse.Namespace) -> Path:
    source_path = Path(args.input)
    if not source_path.is_dir():
        print("Project directory must be a directory!", file=sys.stderr)
        sys.exit(1)
    return source_path

def GetProjectName(args: argparse.Namespace) -> str:
    return getattr(args, "override_name", None) or GetSourcePath(args).name

def GetDestinationPath(args: argparse.Namespace) -> Path:
    destination_path = GetSourcePath(args) / "bin" / globals.GetOSDir() / args.config / GetProjectName(args)
    if not destination_path.exists():
        print(f"Output directory {destination_path} does not exist! Creating it now.")
        destination_path.mkdir(parents=True, exist_ok=True)
    return destination_path