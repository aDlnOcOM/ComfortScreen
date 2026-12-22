"""Build ComfortScreen with the installed MSVC x64 toolchain."""

import argparse
import hashlib
import os
import struct
import subprocess
from functools import cache
from pathlib import Path
from tempfile import TemporaryDirectory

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
    environment = {}
    for line in output.splitlines():
        key, separator, value = line.partition("=")
        if key and separator:
            environment[key.upper()] = value
    return environment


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
            *(["/MANIFEST:EMBED", f"/MANIFESTINPUT:{ROOT / 'src/app.manifest'}"] if gui else []),
            "/SUBSYSTEM:WINDOWS" if gui else "/SUBSYSTEM:CONSOLE",
            "user32.lib",
            "gdi32.lib",
            "gdiplus.lib",
            "shell32.lib",
            "comctl32.lib",
            "magnification.lib",
            "dxva2.lib",
            "ole32.lib",
            "oleaut32.lib",
            "wbemuuid.lib",
        ],
        cwd=workdir,
        env=msvc_environment(),
        check=True,
    )


def render_resources() -> Path:
    """Use the real panel renderer to generate DPI previews and the executable icon."""
    renderer = BUILD / "render.exe"
    compile_target(renderer, "tools/render.cpp", "src/panel.cpp")
    subprocess.run([renderer], cwd=BUILD, check=True)
    sizes = (16, 24, 32, 48, 64, 128)
    images = [(BUILD / f"icon-{size}.png").read_bytes() for size in sizes]
    with (BUILD / "app.ico").open("wb") as icon:
        icon.write(struct.pack("<HHH", 0, 1, len(images)))
        offset = 6 + 16 * len(images)
        for size, data in zip(sizes, images, strict=True):
            icon.write(struct.pack("<BBBBHHII", size, size, 0, 0, 1, 32, len(data), offset))
            offset += len(data)
        icon.writelines(images)

    resource = BUILD / "app.res"
    subprocess.run(
        [
            Path(msvc_environment()["WINDOWSSDKVERBINPATH"]) / "x64/rc.exe",
            "/nologo",
            "/fo",
            resource,
            ROOT / "src/app.rc",
        ],
        cwd=BUILD,
        env=msvc_environment(),
        check=True,
    )
    return resource


def build_app() -> Path:
    """Build the standalone tray application and return its absolute path."""
    target = DIST / "ComfortScreen.exe"
    compile_target(
        target,
        "src/main.cpp",
        "src/brightness.cpp",
        "src/popup.cpp",
        "src/panel.cpp",
        "src/tray.cpp",
        render_resources(),
        gui=True,
    )
    digest = hashlib.sha256(target.read_bytes()).hexdigest()
    (DIST / "SHA256SUMS.txt").write_text(
        f"{digest}  {target.name}\n", encoding="ascii", newline="\n"
    )
    return target


def main() -> None:
    """Build the executable and optionally check filters on an interactive desktop."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--check-desktop",
        action="store_true",
        help="briefly switch desktop colors, then verify the original matrix after exit",
    )
    args = parser.parse_args()
    target = build_app()
    if args.check_desktop:
        test = BUILD / "test_desktop.exe"
        compile_target(test, "tests/desktop.cpp", "src/brightness.cpp")
        with TemporaryDirectory(dir=BUILD) as local:
            subprocess.run([test, target, local], check=True)


if __name__ == "__main__":
    main()
