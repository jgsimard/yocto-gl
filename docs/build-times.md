# C++26 module build comparison

Measured on December 12, 2026, for the initial module port before the scene I/O
build optimization. Modules reduce incremental implementation-build time in
that snapshot, while clean builds and public-header rebuilds take longer.
See [the subsequent optimization comparison](build-optimization.md) for the
current implementation's before/after results.

This is a historical comparison. The current project requires C++26 modules;
the header build modes, compatibility branches, and header presets have been
removed. The benchmark script now measures module builds only.

| Configuration | Clean build | No-op | App source edit | Library source edit | Public header edit |
| --- | ---: | ---: | ---: | ---: | ---: |
| C++20 headers | 12.383 s | 0.007 s | 1.674 s | 1.913 s | 10.570 s |
| C++26 headers | 13.177 s | 0.007 s | 1.782 s | 1.979 s | 11.472 s |
| C++26 modules | 14.567 s | 0.008 s | 0.824 s | 1.729 s | 12.834 s |

Compared with C++26 headers, modules make the app rebuild 54% faster and the
library rebuild 13% faster. Clean builds take 11% longer, and public-header
rebuilds take 12% longer. Compared with the C++20 header baseline, the module
clean build takes 18% longer and the app rebuild takes 51% less time. These
results are specific to this source layout, compiler, machine, and parallelism.

## Setup

- AMD Ryzen 7 9700X, 8 cores / 16 logical CPUs, 59 GiB RAM.
- Ubuntu Clang 21.1.8 with libstdc++ 16, CMake 4.2.3, Ninja 1.13.2.
- Release mode: `-O3 -DNDEBUG`, strict `-std=c++20` or `-std=c++26` for Yocto
  and its apps, eight build jobs, no compiler cache or unity build.
- All nine default command-line applications and the static library are built.
  Required bundled dependencies are included in the timings. Their language
  settings stay the same in all three configurations.
- OpenGL, Embree, OIDN, CUDA, and test executables are disabled for timing.

## Method

The [benchmark script](../scripts/benchmark-builds.py) copies the working source
to an isolated directory and configures three independent Ninja builds. All
three use the same corrected source. In particular, the C++20 baseline includes
the missing `<climits>` fix and the public-template/constant linkage corrections
needed by the module migration; it is not an untouched checkout of the original
commit. The original checkout fails to compile on this toolchain because
`yocto_modeling.h` uses `UINT_MAX` without including `<climits>`.

Each number is the median of three wall-clock measurements of `cmake --build`,
including compilation, dependency scanning where enabled, archiving, and
linking. Configure time is excluded. Clean builds use `--clean-first`, which
also removes module artifacts. Builds run sequentially; configuration order
rotates each repetition to reduce cache and temperature bias. Filesystem caches
are not flushed, so these are warm-cache build measurements.

For incremental measurements the script touches, then builds after changing
the timestamp of, exactly one file:

- App edit: `apps/ytrace.cpp`.
- Library edit: `libs/yocto/yocto_scene.cpp`, including dependent relinks.
- Public header edit: `libs/yocto/yocto_math.h`, including interface regeneration
  and dependent recompilation in module mode.

These are timestamp invalidations without content changes. A semantic API
change can have different costs. No-op measurements are dominated by build-tool
startup and should not be interpreted as meaningful performance differences.

The umbrella module serializes the broad public API once, which adds work and
ordering constraints to a clean build. Importers can reuse that work on later
builds. A change to the common math header invalidates the umbrella interface
and many importers. The measurements do not justify claiming modules always
make this project build faster.

Raw samples, exact configure commands, machine information, and the source
snapshot fingerprint are saved in [build-times.json](build-times.json). Full
per-build logs from this run are in `build/benchmark-cpp26/logs/` locally.

Measure the current module build with:

```sh
python3 scripts/benchmark-builds.py --cxx clang++-21 --cc clang-21 --jobs 8 --runs 3
```

Use `--ninja /path/to/ninja` if needed, `--build-type Debug` for a debug
comparison, or `--opengl` to include the OpenGL code. Reproducing the original
header comparisons requires the archived source snapshot. Different flags and
parallelism can change the result substantially.

## Validation

The migration's integration test checks exported templates with importer-defined
lambdas, CLI parsing, a scene created by a header-based translation unit and used
by a module importer, shared inline constant identity, BVH intersection, a tiny
render, and PLY/PNG round trips. Checks remain active in Release mode.

Linux C++26 module builds and tests passed with Clang 21.1.8 and GCC 15.2.
Clang's C++20 and C++26 header configurations and its C++26 OpenGL module build
were also checked. GCC 15 requires some standard-library headers before the
import to avoid definition-merging errors; the test covers that include order.
Optional CUDA/OptiX, Embree, OIDN, macOS, and Windows module configurations remain
untested locally. CI has since been updated to build C++26 modules on all three
platforms; the Linux matrix covers OpenGL enabled and disabled.

This port selects C++26 language mode and uses standard named modules, while
preserving header-compatible declarations and ABI. It does not require all
C++26 features to be implemented. See [Clang's feature status](https://clang.llvm.org/cxx_status.html)
and [CMake's module build requirements](https://cmake.org/cmake/help/v3.30/manual/cmake-cxxmodules.7.html).
