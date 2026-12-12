# Build times after standard-library imports

Moving timer formatting into one compiled function reduces an app rebuild
from 1.252 seconds to 0.662 seconds, a 47.1% reduction. Clean builds take
about the same time. All builds continue to use C++26 modules and
`-O3 -DNDEBUG`.

Measured on December 12, 2026, with Clang 21.1.8, libstdc++ 16, CMake 4.5.1,
Ninja 1.13.2, and eight build jobs on a Ryzen 7 9700X. Numbers are median
wall-clock seconds from three runs. The baseline is the committed module
port, `1b4d33c4`, including `import std` and `import std.compat`.

| Scenario | Committed port | Optimized | Observation |
| --- | ---: | ---: | --- |
| Clean build | 8.424 s | 8.520 s | About unchanged; 1.1% slower |
| No-op build | 0.006 s | 0.006 s | About unchanged |
| App source edit | 1.252 s | 0.662 s | 47.1% less time |
| Library source edit | 1.433 s | 1.429 s | About unchanged |
| Public math header edit | 5.824 s | 5.652 s | 3.0% less time in these samples |
| JSON implementation edit | 4.274 s | 4.209 s | About unchanged |

## Changes

Clang time tracing showed app compilation spending substantial time generating
and optimizing standard formatter code. Standard-library modules avoid
repeated header parsing, but consumers can still instantiate templates and
generate code for inline functions.

`_format_duration` now lives in `yocto_cli.cpp`. Its formatting expression is
unchanged, and apps call the compiled function through the module. This avoids
generating the formatter in each app that prints elapsed time. Timer methods
and their output retain the existing API.

The CMake source list also schedules `yocto_diagram.cpp` with the other
expensive jobs. Previously, this compilation started late and delayed the
static library and app links. The ordering keeps the new implementation file
from causing that delay in the measured eight-job build.

## Method and evidence

The benchmark uses isolated source copies, disables compiler launchers, and
builds the static library and all nine default apps. OpenGL, Embree, OIDN,
CUDA, and test executables are disabled for timing. Clean builds remove
module artifacts. Incremental scenarios touch the app, library, public math
header, or current JSON implementation, respectively. Times include scanning,
compilation, archiving, and linking; configuration is excluded.

The three baseline samples were collected during the initial comparison.
The final optimized source was measured in a subsequent three-run batch
with identical settings. Builds ran sequentially with no competing compiler
work; filesystem caches were not flushed. Small differences in unchanged
scenarios should be treated as measurement variation. These results describe
this compiler, machine, and job count; they do not establish serial-build or
other-compiler improvements.

[Raw samples and exact commands](build-optimization-cli.json) include source
fingerprints. Local logs remain under `build/benchmark-cli-json/logs/` for
the baseline and `build/benchmark-cli-final/logs/` for the final source.

To reproduce a paired comparison, save the committed source first:

```sh
mkdir -p build/compile-baseline-1b4d33c4
git archive 1b4d33c4 CMakeLists.txt libs apps exts | tar -x -C build/compile-baseline-1b4d33c4
python3 scripts/benchmark-builds.py \
  --baseline-source build/compile-baseline-1b4d33c4 \
  --cmake /path/to/cmake-4.5 --ninja /path/to/ninja \
  --cxx clang++-21 --cc clang-21 --jobs 8 --runs 3
```

The script alternates configuration order when measuring both sources in
one invocation. Earlier measurements of the
[scene I/O split](build-optimization.md) and
[initial module port](build-times.md) describe older snapshots.

## Verification

Both integration tests pass with Clang 21 using libstdc++ 16, GCC 15,
Clang 21 using libc++ 21, and the Clang OpenGL configuration. The existing
module smoke test checks timer formatting against `01:02:03.004`; the
formatting expression and duration arithmetic are unchanged. Compiler
compatibility checks ran after the timing batches.
