"""Run ty with the package paths from uv's resolved requirements environment."""

import subprocess
import sys
from pathlib import Path

# uv can expose dependencies through executable .pth files, which ty does not run.
command = [sys.executable, "-m", "ty", "check"]
for path in sys.path:
    if Path(path).name == "site-packages":
        command.extend(["--extra-search-path", path])
raise SystemExit(subprocess.call(command))
