#!/usr/bin/env python3
"""Convert the version 4.0 scene fixtures with the current converter."""

import argparse
import subprocess
from pathlib import Path

from yocto_apps import ROOT, app_command


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path)
    args = parser.parse_args()
    for filename in sorted((ROOT / "tests/_version40").glob("*/*.json")):
        output = ROOT / "tests" / filename.relative_to(ROOT / "tests/_version40")
        subprocess.run(
            app_command(
                "yconvert",
                "--scene",
                filename,
                "--output",
                output,
                build_dir=args.build_dir,
            ),
            check=True,
        )


if __name__ == "__main__":
    main()
