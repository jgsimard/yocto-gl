#!/usr/bin/env python3
"""Batch shape conversion and scene previews with the current applications."""

import json
import subprocess
from pathlib import Path

import click
from yocto_apps import app_command


@click.group()
def run():
    pass


def process(
    directory: Path,
    inputs,
    output_directory: str,
    suffix: str,
    application: str,
    input_option: str,
    *options: str,
    timeout: int,
    report: str,
):
    result: dict[str, list[str]] = {"ok": []}
    destination = directory / output_directory
    destination.mkdir(parents=True, exist_ok=True)
    for source in inputs:
        output = destination / source.with_suffix(suffix).name
        command = app_command(
            application, input_option, source, "--output", output, *options
        )
        try:
            status = subprocess.run(command, timeout=timeout, check=False).returncode
            category = (
                "app_terminated" if status < 0 else "app_error" if status else "ok"
            )
        except OSError:
            category = "os_error"
        except subprocess.TimeoutExpired:
            category = "app_timeout"
        result.setdefault(category, []).append(str(source))
    (directory / report).write_text(json.dumps(result, indent=2) + "\n")


@run.command()
@click.option(
    "--dirname",
    "-d",
    required=True,
    type=click.Path(exists=True, file_okay=False, path_type=Path),
)
def draw(dirname: Path):
    process(
        dirname,
        sorted((dirname / "scenes").glob("*.json")),
        "images",
        ".jpg",
        "ytrace",
        "--scene",
        "--sampler",
        "eyelight",
        "--resolution",
        "640",
        "--samples",
        "16",
        timeout=5,
        report="result.json",
    )


@run.command()
@click.option(
    "--dirname",
    "-d",
    required=True,
    type=click.Path(exists=True, file_okay=False, path_type=Path),
)
def convert(dirname: Path):
    sources = sorted(
        [*(dirname / "original").glob("*.obj"), *(dirname / "original").glob("*.stl")]
    )
    process(
        dirname,
        sources,
        "meshes",
        ".ply",
        "yconverts",
        "--shape",
        "--aspositions",
        timeout=30,
        report="convert.json",
    )


if __name__ == "__main__":
    run()
