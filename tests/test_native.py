"""Exercise the native implementation without changing the desktop."""

import subprocess

from build import BUILD, compile_target


def test_desktop_filters() -> None:
    """Check matrix composition, error handling, ownership and exact restoration."""
    target = BUILD / "test_filters.exe"
    compile_target(target, "tests/filters.cpp")
    subprocess.run([target], check=True, timeout=10)
