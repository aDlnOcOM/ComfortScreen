"""Build ComfortScreen with the installed MSVC x64 toolchain."""

import os
import subprocess
from functools import cache
from pathlib import Path

ROOT = Path(__file__).resolve().parent
BUILD = ROOT / "build"
DIST = ROOT / "dist"


@cache
def msvc_environment() -> dict[str, str]:
    """Return an isolated x64 developer environment from Visual Studio or Build Tools."""
    installer = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio" / "Installer"
    location = subprocess.check_output(
        [
            installer / "vswhere.exe",
            "-latest",
            "-products",
            "*",
            "-requires",
            "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
            "-property",
            "installationPath",
            "-utf8",
        ],
        encoding="utf-8",
    ).strip()
    if not location:
        raise RuntimeError("Install the Visual Studio C++ desktop workload and Windows SDK.")
    init = Path(location) / "VC/Auxiliary/Build/vcvars64.bat"
    output = subprocess.check_output(
        f'cmd.exe /d /u /c call "{init}" >nul && set',
        encoding="utf-16-le",
    )
    return {
        key.upper(): value
        for line in output.splitlines()
        if "=" in line[1:]
        for key, value in [line.split("=", 1)]
    }


def compile_target(output: Path, *sources: str | Path, gui: bool = False) -> None:
    """Compile and link a native x64 target with a static C++ runtime."""
    workdir = BUILD / output.stem
    workdir.mkdir(parents=True, exist_ok=True)
    output.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(
        [
            Path(msvc_environment()["VCTOOLSINSTALLDIR"]) / "bin/Hostx64/x64/cl.exe",
            "/nologo",
            "/std:c++17",
            "/permissive-",
            "/utf-8",
            "/W4",
            "/WX",
            "/EHsc",
            "/MT",
            "/O1",
            "/Gy",
            "/Gw",
            "/DUNICODE",
            "/D_UNICODE",
            "/DNOMINMAX",
            "/D_WIN32_WINNT=0x0A00",
            "/I",
            ROOT / "src",
            *(ROOT / source for source in sources),
            f"/Fe:{output}",
            "/link",
            "/OPT:REF",
            "/OPT:ICF",
            "/SUBSYSTEM:WINDOWS" if gui else "/SUBSYSTEM:CONSOLE",
            "user32.lib",
            "gdi32.lib",
            "gdiplus.lib",
            "shell32.lib",
            "comctl32.lib",
            "magnification.lib",
        ],
        cwd=workdir,
        env=msvc_environment(),
        check=True,
    )
