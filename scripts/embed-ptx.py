"""Embed an OptiX PTX file as the null-terminated yocto_cutrace_ptx C array."""

import sys
from pathlib import Path


def main():
    source, output = map(Path, sys.argv[1:])
    data = source.read_bytes() + b"\0"
    rows = [
        ", ".join(str(byte) for byte in data[start : start + 24])
        for start in range(0, len(data), 24)
    ]
    content = "char yocto_cutrace_ptx[] = {\n  " + ",\n  ".join(rows) + "\n};\n"
    if not output.exists() or output.read_text() != content:
        output.parent.mkdir(parents=True, exist_ok=True)
        output.write_text(content)


if __name__ == "__main__":
    main()
