"""Locate and run the applications from a pcons build."""

import os
import shlex
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def app_command(
    name: str, *arguments: str | Path, build_dir: str | Path | None = None
) -> list[str]:
    build = Path(build_dir or os.environ.get("YOCTO_BUILD_DIR", ROOT / "build/release"))
    executable = build / "bin" / (name + (".exe" if os.name == "nt" else ""))
    if not executable.is_file():
        raise FileNotFoundError(
            f"Missing {executable}: build {name} or set YOCTO_BUILD_DIR"
        )
    return [str(executable.resolve()), *(str(argument) for argument in arguments)]


def run_app(name: str, *arguments: str | Path) -> None:
    command = app_command(name, *arguments)
    print(shlex.join(command), file=sys.stderr)
    subprocess.run(command, check=True)
