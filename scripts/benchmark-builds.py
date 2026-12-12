#!/usr/bin/env python3
"""Measure clean and incremental pcons module builds in isolated source copies."""

import argparse
import datetime
import hashlib
import json
import os
import platform
import shlex
import shutil
import statistics
import subprocess
import sys
import time
from pathlib import Path


def run(command, log):
    start = time.perf_counter()
    with log.open("w") as output:
        result = subprocess.run(command, stdout=output, stderr=subprocess.STDOUT)
    if result.returncode:
        raise RuntimeError(f"Command failed: {command}\n{log.read_text()}")
    return time.perf_counter() - start


def version(command):
    return subprocess.check_output(command, text=True).splitlines()[0]


def copy_source(original, destination):
    destination.mkdir()
    for name in (
        "pcons-build.py",
        "pyproject.toml",
        "uv.lock",
        "requirements-build.txt",
        "requirements-dev.txt",
        "conanfile.py",
        "conan.lock",
    ):
        if (original / name).is_file():
            shutil.copy2(original / name, destination / name)
    for name in ("libs", "apps", "scripts"):
        shutil.copytree(
            original / name,
            destination / name,
            ignore=shutil.ignore_patterns("__pycache__", "*.pyc"),
        )
    if (original / "exts").is_dir():
        shutil.copytree(original / "exts", destination / "exts")
    fingerprint = hashlib.sha256()
    for path in sorted(destination.rglob("*")):
        if path.is_file():
            fingerprint.update(
                path.relative_to(destination).as_posix().encode() + b"\0"
            )
            fingerprint.update(path.read_bytes())
    return fingerprint.hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--pcons",
        default=f"{sys.executable} -m pcons",
        help='Command prefix, e.g. "python -m pcons"',
    )
    parser.add_argument("--ninja", default="ninja")
    parser.add_argument("--toolchain", choices=("llvm", "gcc"), default="llvm")
    parser.add_argument("--cc")
    parser.add_argument("--cxx")
    parser.add_argument(
        "--variant", choices=("release", "debug", "relwithdebinfo"), default="release"
    )
    parser.add_argument("--jobs", type=int, default=os.process_cpu_count() or 1)
    parser.add_argument("--runs", type=int, default=3)
    parser.add_argument(
        "--target", help="A CPU app; omit to build all components and apps"
    )
    parser.add_argument("--opengl", action="store_true")
    parser.add_argument("--work-dir", type=Path)
    parser.add_argument(
        "--baseline-source",
        type=Path,
        help="Compare a saved source tree supporting the same pcons options",
    )
    args = parser.parse_args()
    if args.jobs < 1 or args.runs < 1:
        parser.error("--jobs and --runs must be positive")
    repo = Path(__file__).resolve().parents[1]
    if args.target and (
        args.target == "ycutrace"
        or not (repo / "apps" / f"{args.target}.cpp").is_file()
    ):
        parser.error("--target must name a CPU app")
    cc = args.cc or ("clang-21" if args.toolchain == "llvm" else "gcc-15")
    cxx = args.cxx or ("clang++-21" if args.toolchain == "llvm" else "g++-15")
    pcons = shlex.split(args.pcons)
    if not pcons:
        parser.error("--pcons cannot be empty")
    for name in (pcons[0], args.ninja, cc, cxx):
        if not shutil.which(name):
            parser.error(f"Executable not found: {name}")
    if args.baseline_source and not (args.baseline_source / "pcons-build.py").is_file():
        parser.error("--baseline-source must contain a pcons build")
    stamp = datetime.datetime.now(datetime.timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    work = (args.work_dir or repo / "build" / f"benchmark-{stamp}").resolve()
    work.mkdir(parents=True, exist_ok=False)
    logs = work / "logs"
    logs.mkdir()
    originals = {"pcons": repo}
    if args.baseline_source:
        originals = {"before": args.baseline_source.resolve(), "after": repo}
    sources = {mode: work / f"{mode}-source" for mode in originals}
    hashes = {
        mode: copy_source(original, sources[mode])
        for mode, original in originals.items()
    }
    builds = {mode: work / mode for mode in originals}
    ninja = shutil.which(args.ninja)
    configure = {
        mode: [
            *pcons,
            "-C",
            str(sources[mode]),
            "-B",
            str(build),
            "--ninja",
            ninja,
            "--variant",
            args.variant,
            "generate",
            f"TOOLCHAIN={args.toolchain}",
            f"CC={shutil.which(cc)}",
            f"CXX={shutil.which(cxx)}",
            "YOCTO_APPS=ON",
            "YOCTO_TESTING=OFF",
            "YOCTO_EMBREE=OFF",
            "YOCTO_DENOISE=OFF",
            "YOCTO_CUDA=OFF",
            f"YOCTO_OPENGL={'ON' if args.opengl else 'OFF'}",
        ]
        for mode, build in builds.items()
    }
    metadata = {
        "date_utc": stamp,
        "platform": platform.platform(),
        "logical_cpus": os.cpu_count(),
        "compiler": version([cxx, "--version"]),
        "c_compiler": version([cc, "--version"]),
        "pcons": version([*pcons, "--version"]),
        "ninja": version([ninja, "--version"]),
        "jobs": args.jobs,
        "runs": args.runs,
        "variant": args.variant,
        "target": args.target,
        "opengl": args.opengl,
        "source_sha256": hashes,
        "source_commit": subprocess.check_output(
            ["git", "-C", str(repo), "rev-parse", "HEAD"], text=True
        ).strip(),
        "source_is_working_tree": True,
        "configure_commands": configure,
        "environment": {
            key: os.environ[key]
            for key in (
                "CFLAGS",
                "CXXFLAGS",
                "LDFLAGS",
                "PYTHONPATH",
                "CONAN_HOME",
                "PCONS_CONAN",
                "PKG_CONFIG_PATH",
            )
            if key in os.environ
        },
    }
    if Path("/proc/cpuinfo").exists():
        metadata["cpu"] = next(
            line.split(":", 1)[1].strip()
            for line in Path("/proc/cpuinfo").read_text().splitlines()
            if line.startswith("model name")
        )
    metadata["configure_seconds"] = {
        mode: run(command, logs / f"{mode}-configure.log")
        for mode, command in configure.items()
    }
    commands = {
        mode: [ninja, "-C", str(build), "-j", str(args.jobs)]
        + ([f"bin/{args.target}"] if args.target else [])
        for mode, build in builds.items()
    }
    metadata["build_commands"] = commands
    edits = {
        "app-edit": f"apps/{args.target or 'ytrace'}.cpp",
        "library-edit": "libs/yocto/yocto_scene.cpp",
        "cli-implementation-edit": "libs/yocto/yocto_cli.cpp",
        "cli-interface-edit": "libs/yocto/yocto_cli.cppm",
        "header-edit": "libs/yocto/yocto_math.h",
        "json-edit": "libs/yocto/yocto_sceneio_json.cpp",
        "modeling-interface-edit": "libs/yocto/yocto_modeling.cppm",
        "modeling-implementation-edit": "libs/yocto/yocto_modeling.cpp",
    }
    samples = {
        mode: {scenario: [] for scenario in ("clean", "no-op", *edits)}
        for mode in sources
    }
    for repeat in range(args.runs):
        order = list(sources) if repeat % 2 == 0 else list(reversed(sources))
        for mode in order:
            for scenario in samples[mode]:
                if scenario == "clean":
                    run(
                        [ninja, "-C", str(builds[mode]), "-t", "clean"],
                        logs / f"{mode}-{repeat + 1}-cleaning.log",
                    )
                path = sources[mode] / edits[scenario] if scenario in edits else None
                if (
                    scenario == "modeling-implementation-edit"
                    and path is not None
                    and not path.exists()
                ):
                    path = sources[mode] / "libs/yocto/yocto_modeling.cppm"
                old_stat = path.stat() if path else None
                if path:
                    path.touch()
                try:
                    elapsed = run(
                        commands[mode], logs / f"{mode}-{repeat + 1}-{scenario}.log"
                    )
                finally:
                    if path and old_stat is not None:
                        os.utime(path, ns=(old_stat.st_atime_ns, old_stat.st_mtime_ns))
                samples[mode][scenario].append(elapsed)
                print(
                    f"{repeat + 1}/{args.runs} {mode:8} {scenario:24} {elapsed:.3f}s",
                    flush=True,
                )
                medians = {
                    m: {
                        s: statistics.median(values)
                        for s, values in data.items()
                        if values
                    }
                    for m, data in samples.items()
                }
                (work / "results.json").write_text(
                    json.dumps(
                        {"metadata": metadata, "seconds": samples, "medians": medians},
                        indent=2,
                    )
                    + "\n"
                )
    print(f"Raw samples and commands: {work / 'results.json'}")


if __name__ == "__main__":
    main()
