"""Compile a full Clang BMI using its explicit, scanner-resolved imports."""

import os
import shlex
import sys
from pathlib import Path


def main():
    imports = [
        flag
        for flag in shlex.split(Path(sys.argv[1]).read_text())
        if flag.startswith("-fmodule-file=")
    ]
    os.execvp(sys.argv[2], [sys.argv[2], *imports, *sys.argv[3:]])


if __name__ == "__main__":
    main()
