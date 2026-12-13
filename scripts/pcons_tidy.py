"""Run clang-tidy against Ninja's resolved C++ module commands."""

import json
import os
import re
import shlex
import shutil
import subprocess
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path

import click


def expand_response_files(arguments: list[str], directory: Path) -> list[str]:
    result = []
    for argument in arguments:
        if argument.startswith("@"):
            contents = (directory / argument[1:]).read_text()
            result.extend(expand_response_files(shlex.split(contents), directory))
        else:
            result.append(argument)
    return result


def tidy_commands(entries: list[dict], root: Path, compiler: str) -> list[dict]:
    commands = {}
    for entry in entries:
        directory = Path(entry["directory"])
        source = (directory / entry["file"]).resolve()
        if source.suffix not in {".cpp", ".cppm"}:
            continue
        if not source.is_relative_to(root):
            continue
        relative = source.relative_to(root)
        if relative.parts[0] not in {"libs", "apps", "tests"}:
            continue
        if "ext" in relative.parts:
            continue
        arguments = shlex.split(entry["command"])
        if arguments[0] != compiler:
            continue
        # Keep explicit BMI imports, but never write BMIs, objects, or depfiles
        # from a clang-tidy frontend action.
        cleaned = []
        iterator = iter(expand_response_files(arguments, directory))
        for argument in iterator:
            if argument in {"-o", "-MF", "-MT", "-MQ", "-fmodule-output"}:
                next(iterator)
            elif argument not in {"-c", "--precompile", "-MD", "-MMD"}:
                if not argument.startswith("-fmodule-output="):
                    cleaned.append(argument)
        commands[source] = {
            "directory": str(directory),
            "file": str(source),
            "arguments": cleaned,
        }
    return list(commands.values())


def find_tidy(compiler: str, explicit: str) -> str:
    version = subprocess.check_output([compiler, "-dumpversion"], text=True).strip()
    major = version.split(".")[0]
    compiler_path = Path(shutil.which(compiler) or compiler).resolve()
    candidates = (
        [explicit]
        if explicit
        else [
            str(compiler_path.with_name(f"clang-tidy-{major}")),
            str(compiler_path.with_name("clang-tidy")),
            f"clang-tidy-{major}",
            "clang-tidy",
        ]
    )
    tool = next((path for name in candidates if (path := shutil.which(name))), None)
    if tool is None:
        raise click.ClickException(
            f"Install clang-tidy {version}, or set CLANG_TIDY to its executable."
        )
    output = subprocess.check_output([tool, "--version"], text=True)
    match = re.search(r"version\s+([\d.]+)", output)
    if not match or match[1] != version:
        raise click.ClickException(f"clang-tidy must match Clang {version}: {tool}")
    return tool


def run_tidy(
    root: Path, build: Path, compiler: str, explicit: str, jobs: int | None
) -> None:
    tool = find_tidy(compiler, explicit)
    ninja = os.environ.get("NINJA", "ninja")
    entries = json.loads(
        subprocess.check_output([ninja, "-C", str(build), "-t", "compdb"], text=True)
    )
    commands = tidy_commands(entries, root.resolve(), compiler)
    if not commands:
        raise click.ClickException("No Yocto C++ compilation commands found.")
    database = build / "clang-tidy"
    database.mkdir(exist_ok=True)
    (database / "compile_commands.json").write_text(
        json.dumps(commands, indent=2) + "\n"
    )
    click.echo(
        f"Checking {len(commands)} Yocto translation units with {Path(tool).name}."
    )

    def check(entry: dict) -> subprocess.CompletedProcess[str]:
        return subprocess.run(
            [tool, "-p", str(database), "--quiet", entry["file"]],
            cwd=root,
            text=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
        )

    failures = 0
    with ThreadPoolExecutor(max_workers=jobs or os.process_cpu_count() or 1) as pool:
        futures = [pool.submit(check, entry) for entry in commands]
        for future in as_completed(futures):
            result = future.result()
            if result.returncode and result.stdout:
                click.echo(result.stdout.rstrip())
            failures += result.returncode != 0
    if failures:
        raise click.ClickException(
            f"clang-tidy failed for {failures} translation units."
        )
    click.echo("clang-tidy passed.")
