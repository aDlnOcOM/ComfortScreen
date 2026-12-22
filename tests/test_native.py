"""Exercise the native implementation without changing the desktop."""

import subprocess

from build import BUILD, compile_target


def test_desktop_filters() -> None:
    """Check matrix composition, error handling, ownership and exact restoration."""
    target = BUILD / "test_filters.exe"
    compile_target(target, "tests/filters.cpp")
    subprocess.run([target], check=True, timeout=10)


def test_popup() -> None:
    """Check row bounds, animations, real switch pixels and tray icons at four DPIs."""
    target = BUILD / "test_popup.exe"
    compile_target(target, "tests/popup.cpp", "src/popup.cpp", "src/panel.cpp")
    subprocess.run([target], check=True, timeout=10)
