# Build-time optimization

The scene I/O implementation is now split into independent compiler jobs.
On this machine, clean C++26 module builds take 38% less time, and rebuilds
after editing the common math header take 40% less time. Release settings
remain `-O3 -DNDEBUG`; the public module and header APIs are preserved.

These measurements predate the removal of the header build mode. The project
now builds C++26 modules exclusively; the recorded before/after samples remain
unchanged.

They also predate standard-library imports. The current implementation imports
`std` and `std.compat` and requires CMake 4.5; the table below describes the
earlier source snapshot, not a fresh measurement of that implementation.

Measured on December 12, 2026, using Clang 21.1.8, libstdc++ 16, CMake 4.2.3,
Ninja 1.13.2, and eight build jobs on a Ryzen 7 9700X. Numbers are median
wall-clock seconds across three runs for each configuration.

| Scenario | Before | After | Time reduction |
| --- | ---: | ---: | ---: |
| Clean build | 14.850 s | 9.254 s | 37.7% |
| No-op build | 0.009 s | 0.009 s | Startup noise |
| App source edit | 0.859 s | 0.859 s | Unchanged |
| Library source edit | 1.780 s | 1.812 s | About unchanged |
| Public math header edit | 13.063 s | 7.816 s | 40.2% |
| JSON implementation edit | 10.605 s | 4.402 s | 58.5% |

## What changed

Clang time tracing identified `yocto_sceneio.cpp` as the critical compiler
job: about 11.1 seconds, including 4.0 seconds in the frontend and 7.1 seconds
in the backend. Template instantiation and optimization in the combined JSON,
image, mesh, and scene-format implementation dominated the build's tail.

The implementation is now organized as:

- `yocto_sceneio.cpp`: filesystem and file helpers, presets, public scene
  dispatch, and shared scene fixes.
- `yocto_sceneio_image.cpp`: image and texture I/O.
- `yocto_sceneio_shape.cpp`: mesh and subdivision I/O, PLY/STL scene wrappers.
- `yocto_sceneio_formats.cpp`: OBJ, PBRT, and Mitsuba scene conversion.
- `yocto_sceneio_gltf.cpp`: glTF scene conversion.
- `yocto_sceneio_json.cpp`: current JSON scene loading and saving.
- `yocto_sceneio_json_legacy.cpp`: JSON versions 4.0 and 4.1.

Small shared helpers live in private headers and `yocto::sceneio_detail`;
the public headers and named-module interfaces do not expose them. Only the
two JSON implementation units parse the JSON dependency. The JSON parser and
serializer entry points are defined in the current JSON source file, avoiding
their instantiation in the legacy reader. CMake lists the expensive independent
jobs first so Ninja can start them early.

This trades a single long compilation for more work that can run in parallel.
The benefit depends on available build jobs. Additional files repeat some
parsing, so serial builds may gain less or take longer; serial builds were not
benchmarked. This change does not make app-only or unrelated implementation
rebuilds materially faster.

## Comparison method

The benchmark copies the source tree from immediately before this optimization
and the working source tree into isolated directories. Both use C++26 modules,
the same compiler, the same flags, and the same bundled dependencies. All nine
default apps and the static library are built. OpenGL, Embree, OIDN, CUDA,
compiler caches, unity builds, and test executables are disabled for timing.

Clean measurements use `--clean-first`, including removal of module artifacts.
Other scenarios first touch `apps/ytrace.cpp`, `libs/yocto/yocto_scene.cpp`, or
`libs/yocto/yocto_math.h`, then build. The JSON scenario touches the original
monolithic `yocto_sceneio.cpp` before the split and `yocto_sceneio_json.cpp`
afterward. These are timestamp invalidations, not semantic API changes.
Configure time is excluded; scanning, compilation, archiving and linking are
included. Configurations run sequentially and their order alternates between
repetitions. Filesystem caches are not flushed.

The original source snapshot is retained locally at `build/build-time-before`.
Reproduce this comparison with:

```sh
python3 scripts/benchmark-builds.py \
  --baseline-source build/build-time-before \
  --ninja /path/to/ninja --cxx clang++-21 --cc clang-21 --jobs 8 --runs 3
```

For another checkout, save its `CMakeLists.txt`, `libs`, `apps`, and `exts`
directories before changing the implementation, and pass that source directory
as `--baseline-source`. Without this option, the script measures the current
C++26 module build.

All 36 samples, exact configure commands, source fingerprints, and machine
details are in [build-optimization.json](build-optimization.json). Full logs
are available locally in `build/benchmark-build-optimization/logs/`. The
[initial module-port comparison](build-times.md) remains available separately.

## Verification and scope

Regression checks exercise the public API across separate module importers,
exported templates, BVH intersection, rendering, image and shape I/O,
scene round trips for JSON/OBJ/PLY/STL/glTF, both legacy JSON readers, PBRT
fixture import and export smoke checks, Mitsuba export, and malformed JSON.
The existing PBRT exporter performs only partial geometry conversion, so its
output is not treated as a lossless round trip.

The new format tests exposed two existing crashes, fixed in the moved code:
STL scene loading omitted the loaded mesh before creating its instance, and
glTF export called `cgltf_free` without installing a deallocation callback.
Those fixes are covered by the STL/glTF round trips. Other format conversion
algorithms retain their previous behavior.

The set of public strong library symbols matches the previous build. All
integration tests passed for the measured snapshot with Clang C++26 modules,
C++26 headers, C++20 headers, GCC 15 C++26 modules, and Clang C++26 modules with
OpenGL. The current tests use modules exclusively. A one-sample render
of the repository's `features1` scene at resolution 16 produces byte-identical
PNG files before and after the optimization. Optional CUDA/OptiX, Embree, OIDN,
macOS, and Windows configurations remain untested locally.
