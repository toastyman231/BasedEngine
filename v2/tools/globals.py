import subprocess, os
from pathlib import Path

ENGINE_NAME = "based"
ENGINE_DIR  = Path(__file__).resolve().parent.parent

# Tools version, not engine version. Tbh I don't even really use this for anything
V_MAJOR = 2
V_MINOR = 1

class Icons:
    def __init__(self, is_ci_mode):
        self.ci = is_ci_mode

    def BULLET(self):
        if not self.ci:
            return "•"
        else:
            return "*"
    def CHECK(self):
        if not self.ci:
            return "✓"
        else:
            return "+"
    def WARN(self):
        if not self.ci:
            return "⚠"
        else:
            return "!"
    def BAR_FULL(self):
        if not self.ci:
            return "█"
        else:
            return "#"
    def BAR_EMPTY(self):
        if not self.ci:
            return "░"
        else:
            return "-"

import sys, platform
PLATFORM = sys.platform

for x in platform.uname():
    if "microsoft" in x.lower():
        PLATFORM = "windows"
        break

def IsWindows():
    return PLATFORM == "windows" or PLATFORM == "win32"

def IsLinux():
    return PLATFORM == "linux"

def IsMac():
    return PLATFORM == "darwin"

def GetOSDir():
    if IsWindows(): return "Windows"
    if IsLinux(): return "Linux"
    if IsMac(): return "Mac"
    else: return ""

def GetOSExtension():
    if IsWindows(): return ".exe"
    else: return ""

def SafeCopyDir(src, dest):
    ret = 0
    if IsWindows():
        ret = subprocess.call(["cmd.exe", "/c", "robocopy", src, dest, "/E"])
    elif IsLinux() or IsMac():
        ret = subprocess.call(["cp", "-R", src, dest])
    else: ret = 1
    return ret

def CopyBuildFiles(dest, project):
    try:
        # Copy premake5 template
        premakeFile = open("{}/Templates/premakeTemplate.txt".format(os.getcwd()), "r").read();
        #premakeFile = premakeFile.replace("ENGINE_LOCATION", os.getcwd())
        premakeFile = premakeFile.replace("PROJ_NAME", project)
        #premakeFile = premakeFile.replace("\\", "\\\\")
        finalFile = open("{}/premake5.lua".format(dest), "x")
        finalFile.write(premakeFile)
        finalFile.close()
    except:
        print("Either premake file already exists, or could not find template to create!")
        ret = 1
    return

def CheckForPremakeScript(loc, project):
    if not os.path.exists("{}/premake5.lua".format(loc)):
        print("WARNING: A premake5.lua script was not found in: {}".format(loc))

        try:
            choice = input("\nWould you like to clone a basic premake template to this directory? [Y/n]: ").strip().lower()
        except EOFError:
            choice = "y"

        if choice in ("", "y", "yes"):
            CopyBuildFiles(loc, project)

def GetPythonCommand() -> str:
    """
    Tests if 'python3' is available and valid.
    Returns 'python3' if successful, otherwise falls back to 'python'.
    """
    # Windows specific fix to prevent a console window from briefly flashing
    startupinfo = None
    if IsWindows():
        startupinfo = subprocess.STARTUPINFO()
        startupinfo.dwFlags |= subprocess.STARTF_USESHOWWINDOW

    try:
        # Run 'python3 --version' safely in the background
        result = subprocess.run(
            ["python3", "--version"],
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            timeout=3, # Prevent hanging if a broken alias blocks the thread
            startupinfo=startupinfo
        )
        
        # Check if it returned a success code (0) and contains "Python" in the output
        # (This protects against Microsoft Store shortcuts that return empty or error stubs)
        if result.returncode == 0 and "Python" in (result.stdout + result.stderr):
            return "python3"
            
    except (FileNotFoundError, subprocess.SubprocessError):
        # Catching FileNotFoundError handles systems where 'python3' doesn't exist at all
        pass

    return "python"

def MakeOutputPath(input_path, project_root, destination_root, extension_override=""):
    # If the file is inside PostBuildCopy, calculate relativity from ENGINE_DIR instead
    if "PostBuildCopy" in input_path.parts or input_path.is_relative_to(ENGINE_DIR):
        relative = input_path.relative_to(ENGINE_DIR)
    else:
        relative = input_path.relative_to(project_root)

    output_path = destination_root / relative

    # Binaries in PostBuildCopy/PLATFORM/ are stripped of both components so
    # they land directly in the output root alongside the exe, e.g.:
    #   engine/PostBuildCopy/Windows/foo.dll  ->  bin/Release/foo.dll
    parts = list(output_path.parts)
    for i, part in enumerate(parts):
        if part == "PostBuildCopy" and i + 1 < len(parts):
            # Drop "PostBuildCopy" and the platform subdirectory that follows it
            filtered_parts = parts[:i] + parts[i + 2:]
            output_path = Path(*filtered_parts) if filtered_parts else output_path
            break

    if extension_override:
        output_path = output_path.with_suffix(extension_override)

    return output_path

def GetSearchPaths(source_path: Path) -> list[Path]:
    paths_to_search = []
    if sys.platform == "win32":
        paths_to_search.append(ENGINE_DIR / "PostBuildCopy" / "Windows")
    elif sys.platform == "linux":
        paths_to_search.append(ENGINE_DIR / "PostBuildCopy" / "Linux")
    elif sys.platform == "darwin":
        paths_to_search.append(ENGINE_DIR / "PostBuildCopy" / "MacOS")

    paths_to_search.append(ENGINE_DIR / "based" / "shaders")

    paths_to_search.append(source_path / "Assets")
    paths_to_search.append(ENGINE_DIR / "Assets")
    return paths_to_search

def CollectAllProjectFiles(paths_to_search: list[Path]) -> list[Path]:
    all_files = []
    while paths_to_search:
        current_path = paths_to_search.pop(0)

        if not current_path.exists():
            continue

        for item in current_path.iterdir():
            if item.is_dir():
                paths_to_search.append(item)
            elif item.is_file():
                all_files.append(item)
    return all_files