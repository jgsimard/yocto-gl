#!/usr/bin/env python3
"""Build, test, format, and preview documentation for Yocto/GL."""

import argparse
import importlib.util
import shutil
import subprocess
import sys
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "command",
        choices=(
            "release",
            "debug",
            "relwithdebinfo",
            "test",
            "clean",
            "format",
            "docs",
        ),
    )
    parser.add_argument("variables", nargs="*", help="pcons KEY=value options")
    parser.add_argument("--build-dir", "-B", type=Path)
    parser.add_argument("--jobs", "-j", type=int, default=8)
    parser.add_argument("--ninja")
    parser.add_argument("--clear", action="store_true")
    parser.add_argument("--deploy", action="store_true")
    args = parser.parse_intermixed_args()
    root = Path(__file__).resolve().parents[1]

    def run(command):
        subprocess.run(command, cwd=root, check=True)

    if args.command == "format":
        for path in sorted((root / "libs/yocto").glob("yocto*")):
            if path.suffix in (".h", ".cpp", ".cppm") and "shapedata" not in path.name:
                run(["clang-format", "-i", "-style=file", str(path)])
        for path in sorted((root / "apps").glob("*.cpp")):
            run(["clang-format", "-i", "-style=file", str(path)])
        return
    if args.command == "docs":
        run(["mkdocs", "gh-deploy" if args.deploy else "serve"])
        return
    if importlib.util.find_spec("pcons"):
        pcons = [sys.executable, "-m", "pcons"]
    elif shutil.which("pcons"):
        pcons = ["pcons"]
    else:
        pcons = [
            "uvx",
            "--with",
            "conan==2.35.0",
            "--with",
            "cmake>=3.24,<5",
            "--with",
            "ninja",
            "pcons==0.34.0",
        ]
    build = args.build_dir or Path("build") / (
        args.command
        if args.command in ("release", "debug", "relwithdebinfo")
        else "release"
    )
    command = [*pcons, "-B", str(build)]
    if args.ninja:
        command.extend(["--ninja", args.ninja])
    if args.command == "clean":
        run([*command, "clean"])
    elif args.command == "test":
        run([*command, "test", "-j", str(args.jobs)])
    else:
        if args.clear and (root / build / "build.ninja").is_file():
            run([*command, "clean"])
        run(
            [*command, "--variant", args.command, "-j", str(args.jobs), *args.variables]
        )


if __name__ == "__main__":
    main()
