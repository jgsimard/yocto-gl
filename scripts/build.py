#!/usr/bin/env python3
"""Build, test, format, and preview documentation for Yocto/GL."""

import argparse
import subprocess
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
    parser.add_argument(
        "--jobs", "-j", type=int, help="parallel jobs (default: automatic)"
    )
    parser.add_argument("--ninja")
    parser.add_argument("--clear", action="store_true")
    parser.add_argument("--deploy", action="store_true")
    args = parser.parse_intermixed_args()
    if args.jobs is not None and args.jobs < 1:
        parser.error("--jobs must be positive")
    root = Path(__file__).resolve().parents[1]

    def run(command):
        subprocess.run(command, cwd=root, check=True)

    if args.command == "format":
        run(["prek", "run", "clang-format", "--all-files"])
        return
    if args.command == "docs":
        run(["mkdocs", "gh-deploy" if args.deploy else "serve"])
        return
    pcons = ["uv", "run", "--locked", "pcons"]
    jobs = ["-j", str(args.jobs)] if args.jobs is not None else []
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
        run([*command, "test", *jobs])
    else:
        if args.clear and (root / build / "build.ninja").is_file():
            run([*command, "clean"])
        run([*command, "--variant", args.command, *jobs, *args.variables])


if __name__ == "__main__":
    main()
