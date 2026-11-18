#!/usr/bin/env python3

import os

def ensure_dependencies():
    import importlib
    import subprocess
    import sys

    required = {
        "PIL": "Pillow",
        "colorama": "colorama",
        "slangpy": "slangpy",
    }

    missing = []

    for module, package in required.items():
        try:
            importlib.import_module(module)
        except ImportError:
            missing.append(package)

    if not missing:
        return

    print("The following required Python packages are missing:")
    for pkg in missing:
        print(f"  - {pkg}")

    try:
        choice = input("\nWould you like to install them now? [Y/n]: ").strip().lower()
    except EOFError:
        choice = "y"

    if choice not in ("", "y", "yes"):
        print("Dependencies not installed. Exiting.")
        sys.exit(1)

    print("\nInstalling dependencies...\n")

    try:
        subprocess.check_call(
            [sys.executable, "-m", "pip", "install", *missing]
        )
    except subprocess.CalledProcessError:
        print("\nFailed to install dependencies. Please install them manually:")
        print(f"  pip install {' '.join(missing)}")
        sys.exit(1)

    print("\nDependencies installed successfully. Restarting...\n")
    os.execv(sys.executable, [sys.executable] + sys.argv)

ensure_dependencies()