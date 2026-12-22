"""Exercise the native implementation without changing the desktop."""

import subprocess
from pathlib import Path

from build import BUILD, compile_target


def test_desktop_filters() -> None:
    """Check matrix composition, error handling, ownership and exact restoration."""
    target = BUILD / "test_filters.exe"
    compile_target(target, "tests/filters.cpp")
    subprocess.run([target], check=True, timeout=10)


def test_popup() -> None:
    """Check row bounds, animations, real switch pixels and tray icons at four DPIs."""
    target = BUILD / "test_popup.exe"
    compile_target(target, "tests/test_popup.cpp", "src/popup.cpp", "src/panel.cpp")
    subprocess.run([target], check=True, timeout=10)


def test_settings(tmp_path: Path) -> None:
    """Round-trip settings and reject invalid levels in a separate profile directory."""
    target = BUILD / "test_settings.exe"
    compile_target(target, "tests/settings.cpp")
    subprocess.run([target, tmp_path], check=True, timeout=10)


def test_brightness() -> None:
    """Check independent display jobs, hotplug, hardware ranges and unsupported screens."""
    target = BUILD / "test_brightness.exe"
    compile_target(target, "tests/test_brightness.cpp", "src/brightness.cpp")
    subprocess.run([target], check=True, timeout=15)
