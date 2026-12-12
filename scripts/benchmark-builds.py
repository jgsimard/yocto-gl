#!/usr/bin/env python3
"""Measure C++26 module builds, optionally comparing a previous source tree."""

import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import statistics
import subprocess
import time


EDITS = {
    "app-edit": "apps/ytrace.cpp",
    "library-edit": "libs/yocto/yocto_scene.cpp",
    "header-edit": "libs/yocto/yocto_math.h",
}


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
    shutil.copy2(original / "CMakeLists.txt", destination)
    for name in ("libs", "apps", "exts"):
        shutil.copytree(original / name, destination / name)
    fingerprint = hashlib.sha256()
    for path in sorted(destination.rglob("*")):
        if path.is_file():
            fingerprint.update(path.relative_to(destination).as_posix().encode() + b"\0")
            fingerprint.update(path.read_bytes())
    return fingerprint.hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxx", default="clang++-21")
    parser.add_argument("--cc", default="clang-21")
    parser.add_argument("--ninja", default="ninja")
    parser.add_argument("--cmake", default="cmake")
    parser.add_argument("--jobs", type=int, default=8)
    parser.add_argument("--runs", type=int, default=3)
    parser.add_argument("--build-type", choices=["Release", "Debug", "RelWithDebInfo"],
                        default="Release")
    parser.add_argument("--opengl", action="store_true")
    parser.add_argument("--target", help="Measure one bundled app instead of all targets")
    parser.add_argument("--work-dir", type=Path)
    parser.add_argument("--baseline-source", type=Path,
                        help="Compare a previous source tree against the working tree, both as C++26 modules")
    args = parser.parse_args()
    if args.runs < 1 or args.jobs < 1:
        parser.error("--runs and --jobs must be positive")
    for name in (args.cc, args.cxx, args.ninja, args.cmake):
        if not shutil.which(name):
            parser.error(f"Executable not found: {name}")
    if args.baseline_source and not (args.baseline_source / "CMakeLists.txt").is_file():
        parser.error("--baseline-source must contain CMakeLists.txt, libs, apps and exts")

    repo = Path(__file__).resolve().parents[1]
    if args.target and not (repo / "apps" / f"{args.target}.cpp").is_file():
        parser.error("--target must name a bundled app")
    stamp = datetime.datetime.now(datetime.timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    work = (args.work_dir or repo / "build" / f"benchmark-{stamp}").resolve()
    # Refuse reuse; in particular, never remove an existing user build directory.
    work.mkdir(parents=True, exist_ok=False)
    source = work / "source"
    fingerprint = copy_source(repo, source)
    mode_sources = {"cpp26-modules": source}
    baseline_fingerprint = None
    if args.baseline_source:
        baseline = work / "baseline-source"
        baseline_fingerprint = copy_source(args.baseline_source.resolve(), baseline)
        mode_sources = {"before-modules": baseline, "after-modules": source}
    logs = work / "logs"
    logs.mkdir()
    env_keys = ("CXXFLAGS", "CFLAGS", "LDFLAGS", "CCACHE_DIR", "SCCACHE_DIR")
    metadata = {
        "date_utc": stamp,
        "platform": platform.platform(),
        "cpu": platform.processor(),
        "logical_cpus": os.cpu_count(),
        "compiler": version([args.cxx, "--version"]),
        "c_compiler": version([args.cc, "--version"]),
        "cmake": version([args.cmake, "--version"]),
        "ninja": version([args.ninja, "--version"]),
        "jobs": args.jobs,
        "runs": args.runs,
        "build_type": args.build_type,
        "opengl": args.opengl,
        "target": args.target,
        "cxx_standard": 26,
        "source_commit": subprocess.check_output(
            ["git", "-C", str(repo), "rev-parse", "HEAD"], text=True).strip(),
        "source_is_working_tree": True,
        "source_sha256": fingerprint,
        "baseline_source": str(args.baseline_source.resolve()) if args.baseline_source else None,
        "baseline_source_sha256": baseline_fingerprint,
        "environment": {key: os.environ[key] for key in env_keys if key in os.environ},
    }
    if Path("/proc/cpuinfo").exists():
        metadata["cpu"] = next(
            (line.split(":", 1)[1].strip() for line in Path("/proc/cpuinfo").read_text().splitlines()
             if line.startswith("model name")), metadata["cpu"])

    configure_commands = {}
    for mode, mode_source in mode_sources.items():
        command = [
            args.cmake, "-S", str(mode_source), "-B", str(work / mode), "-G", "Ninja",
            f"-DCMAKE_MAKE_PROGRAM={shutil.which(args.ninja)}",
            f"-DCMAKE_C_COMPILER={shutil.which(args.cc)}",
            f"-DCMAKE_CXX_COMPILER={shutil.which(args.cxx)}",
            f"-DCMAKE_BUILD_TYPE={args.build_type}",
            "-DCMAKE_C_COMPILER_LAUNCHER=", "-DCMAKE_CXX_COMPILER_LAUNCHER=",
            f"-DYOCTO_OPENGL={'ON' if args.opengl else 'OFF'}",
            "-DYOCTO_APPS=ON", "-DYOCTO_TESTING=OFF",
            "-DYOCTO_EMBREE=OFF", "-DYOCTO_DENOISE=OFF", "-DYOCTO_CUDA=OFF",
        ]
        configure_commands[mode] = command
        run(command, logs / f"{mode}-configure.log")
    metadata["configure_commands"] = configure_commands

    samples = {mode: {scenario: [] for scenario in ["clean", "no-op", *EDITS, "json-edit"]}
               for mode in mode_sources}
    result_path = work / "results.json"
    for repeat in range(args.runs):
        # Rotate order to reduce the influence of cache warmth and drift.
        order = list(mode_sources)
        order = order[repeat % len(order):] + order[:repeat % len(order)]
        for mode in order:
            build = [args.cmake, "--build", str(work / mode), "--parallel", str(args.jobs)]
            if args.target:
                build += ["--target", args.target]
            edits = dict(EDITS)
            if args.target:
                edits["app-edit"] = f"apps/{args.target}.cpp"
            json_path = "libs/yocto/yocto_sceneio_json.cpp"
            edits["json-edit"] = json_path if (mode_sources[mode] / json_path).exists() else "libs/yocto/yocto_sceneio.cpp"
            for scenario in samples[mode]:
                path = mode_sources[mode] / edits[scenario] if scenario in edits else None
                old_stat = path.stat() if path else None
                if path:
                    path.touch()
                command = build + (["--clean-first"] if scenario == "clean" else [])
                try:
                    seconds = run(command, logs / f"{mode}-{repeat + 1}-{scenario}.log")
                finally:
                    if path:
                        os.utime(path, ns=(old_stat.st_atime_ns, old_stat.st_mtime_ns))
                samples[mode][scenario].append(seconds)
                print(f"{repeat + 1}/{args.runs} {mode:15} {scenario:12} {seconds:.3f}s",
                      flush=True)
                medians = {m: {s: statistics.median(values) for s, values in scenarios.items()
                               if values} for m, scenarios in samples.items()}
                result_path.write_text(json.dumps({"metadata": metadata, "seconds": samples,
                                                   "medians": medians}, indent=2) + "\n")

    print("\nMedian wall-clock seconds (configure time excluded):")
    print("| Build | Clean | No-op | App edit | Library edit | Header edit | JSON edit |")
    print("| --- | ---: | ---: | ---: | ---: | ---: | ---: |")
    for mode in mode_sources:
        print("| " + mode + " | " + " | ".join(
            f"{statistics.median(values):.3f}" for values in samples[mode].values()) + " |")
    print(f"\nRaw samples, commands and metadata: {result_path}")


if __name__ == "__main__":
    main()
