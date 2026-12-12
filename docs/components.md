# Component modules and targets

Yocto's implementation is split into component libraries with focused module
interfaces. Consumers import the needed modules and link their component
targets. The `yocto` module and target continue to provide the complete API.

| Module | CMake target | Contents |
| --- | --- | --- |
| `yocto.math` | `yocto_math` | Inline math, color, geometry, sampling, shading, and animation utilities |
| `yocto.image` | `yocto_image` | Image containers, algorithms, and procedural images |
| `yocto.shape` | `yocto_shape` | Mesh data and algorithms |
| `yocto.modeling` | `yocto_shape` / `yocto_modeling` | Modeling templates and procedural geometry |
| `yocto.scene` | `yocto_scene` | Scene data, evaluation, and editing |
| `yocto.bvh` | `yocto_bvh` | Native acceleration structures |
| `yocto.ebvh` | `yocto_ebvh` | Optional Embree acceleration |
| `yocto.trace` | `yocto_trace` | CPU path tracing and optional denoising |
| `yocto.fileio` | `yocto_fileio` | I/O errors, UTF-8 path helpers, and text/binary files |
| `yocto.imageio` | `yocto_imageio` | Image loading/saving and image presets |
| `yocto.modelio` | `yocto_modelio` | Low-level mesh formats |
| `yocto.pbrtio` | `yocto_pbrtio` | Low-level PBRT parsing/writing |
| `yocto.shapeio` | `yocto_shapeio` | Mesh and face-varying mesh I/O and presets |
| `yocto.textureio` | `yocto_textureio` | Scene texture I/O |
| `yocto.sceneio` | `yocto_sceneio` | Scene dispatch, JSON/OBJ/glTF/PBRT/Mitsuba, and scene presets |
| `yocto.cli` | `yocto_cli` | CLI parsing, output, and timers |
| `yocto.diagram` | `yocto_diagram` | Diagram geometry and rendering |
| `yocto.gui` | `yocto_gui` | Optional OpenGL image and scene viewers |
| `yocto.cutrace` | `yocto_cutrace` | Optional CUDA/OptiX tracing |
| `yocto` | `yocto` | Compatibility umbrella for all components |

Shape implementations use modeling templates, and modeling uses shape types.
Their two interfaces therefore belong to one component target. The module
graph is acyclic: the modeling interface imports the shape interface, and
the implementation imports both. `yocto_modeling` is a CMake link alias for
`yocto_shape`; use `yocto_shape` when selecting a build target.

The CUDA-shared inline graphics headers and the host animation API belong to
`yocto.math`, preserving the explicit math implementations and their shared
types. Standard-library modules are built once per configuration. The split
does not change optimization flags or third-party sources.

## Using a component

```cpp
import std;
import yocto.imageio;

int main() {
  auto image = yocto::load_image("input.png");
  yocto::save_image("output.png", image);
}
```

```cmake
add_executable(image_tool main.cpp)
target_link_libraries(image_tool PRIVATE yocto_imageio)
set_target_properties(image_tool PROPERTIES
  CXX_SCAN_FOR_MODULES ON CXX_EXTENSIONS OFF)
```

The linked target supplies module providers, includes, C++26, and its library
dependencies. An image client does not need the `yocto` umbrella. Consumers
that need the entire API can retain `import yocto;` and link `yocto`.

Libraries are now separate archives under the build directory's `bin/` folder.
Use the CMake targets to carry their transitive link dependencies; `libyocto.a`
alone is no longer a bundle of every implementation object.

## Selecting what to build

```sh
cmake --preset modules -DCMAKE_C_COMPILER=clang-21 -DCMAKE_CXX_COMPILER=clang++-21
cmake --build --preset modules --target ytonemap --parallel 8
```

With OpenGL disabled, this builds only math, image processing, file/image I/O,
CLI utilities, and the empty GUI interface, plus their standard-library and
image-codec dependencies. JSON, scene formats, modeling, BVHs, and tracing are
not needed. Other image apps can use the same components.

OpenGL `ytonemap` and `ycolorgrade` also use the GUI component, whose current
implementation includes scene viewers and rendering dependencies. `yimdiff`
and `yimalpha` do not use that component. The default `all` target and the
umbrella still build every component; this split principally helps selective
builds and limits rebuilds after changes to unrelated interfaces.

Host API declarations, types, templates, and inline definitions are written
directly in their `.cppm` providers. Non-inline implementations remain in
`.cpp` files. Host consumers and implementations use named imports.

The remaining library headers have two specific roles:

- `yocto_math.h`, `yocto_color.h`, `yocto_geometry.h`, `yocto_sampling.h`, and
  `yocto_shading.h` share inline code with the CUDA C++17 device source.
- `yocto_fileio_internal.h`, `yocto_sceneio_internal.h`, and
  `yocto_sceneio_json.h` share private implementation helpers. The JSON
  dependency remains outside public module interfaces.

The 19 redundant host API headers have been removed. Optional backend guards
still select OpenGL and CUDA APIs; the host build uses modules exclusively.

## Verification

The existing umbrella smoke test links `yocto` and shares scene types and inline
constants with a separate client importing `yocto.scene`. Scene I/O tests link
`yocto_sceneio`; the image client imports only `yocto.imageio` and `yocto.cli`
and links their two targets. They cover exported templates, CLI formatting,
file/image round trips, scene formats, rendering, and shared type identity.
The parallel helper tests continue to exercise serial and threaded operation.

These four tests pass with Clang/libstdc++, Clang/libc++, GCC 15, and Clang with
OpenGL enabled. CUDA/OptiX, Embree, OIDN, macOS, and Windows configurations
have not been run locally for this change.

After moving declarations into `.cppm`, touching `yocto_cli.cpp` rebuilds only
its implementation object and relinks `ytonemap`. Touching `yocto_cli.cppm`
rebuilds the interface, its implementation, and the app importing it. Neither
change recompiles image or math components. All 19 moved API bodies match
their former headers after removing guards and redundant includes.

Help output and exit status match the baseline for all nine apps. The
`features1` scene at resolution 16, one sample, two bounces, without parallelism
produces byte-identical PNG output. Tonemapping a checker preset to 16 by 16
also produces byte-identical output.

## Build measurements

These component-split measurements predate moving host declarations directly
into `.cppm` files; their original source fingerprints and samples are retained.

Measured on December 12, 2026, with Clang 21.1.8, libstdc++ 16, CMake 4.5.1,
Ninja 1.13.2, and eight build jobs on a Ryzen 7 9700X. Both snapshots use C++26
modules and `-O3 -DNDEBUG`. Values are median wall-clock seconds from three
runs; configuration time is excluded. Scanning, module generation, compilation,
archiving, and linking are included.

Selecting only `ytonemap` with OpenGL disabled:

| Scenario | Before | Components |
| --- | ---: | ---: |
| Clean build | 8.361 s | 2.831 s |
| No-op build | 0.006 s | 0.006 s |
| App source edit | 0.395 s | 0.391 s |
| Scene implementation edit | 1.378 s | 0.006 s |
| Math header edit | 5.619 s | 0.788 s |
| JSON implementation edit | 4.255 s | 0.006 s |

This is 66.1% less time for a clean selected-app build and 86.0% less time
after invalidating the math header. Scene and JSON implementation changes no
longer affect this target. The clean-build log confirms that no scene,
modeling, model-format, JSON, BVH, or renderer implementation is compiled.
Only the math, image, file/image I/O, CLI, and empty GUI component archives,
plus stb and tinyexr archives, are produced.

Building the full default project, including all nine apps:

| Scenario | Before | Components |
| --- | ---: | ---: |
| Clean build | 8.583 s | 8.563 s |
| No-op build | 0.006 s | 0.007 s |
| App source edit | 0.669 s | 0.664 s |
| Scene implementation edit | 1.416 s | 1.383 s |
| Math header edit | 5.736 s | 5.824 s |
| JSON implementation edit | 4.330 s | 4.248 s |

Full-project timing is essentially unchanged. All components still need to
be compiled in that scenario, and math remains a shared dependency of most
components. Small differences do not establish a general improvement.

The benchmark uses isolated source copies, disables compiler launchers and
optional dependencies, and excludes test executables from timing. Clean builds
remove module artifacts. Incremental scenarios touch the named file, then
restore its timestamp after building. No competing compiler work ran during
timing; configuration order alternated between repeats, and filesystem caches
were not flushed. The baseline includes the preceding consolidation changes.

The [selected-app raw samples](component-build-times-ytonemap.json) and
[full-project raw samples](component-build-times-all.json) include commands,
machine details, and matching source fingerprints. Local logs and source
copies remain under `build/benchmark-components-ytonemap/` and
`build/benchmark-components-all/`.

Reproduce the selected-app comparison using a saved previous source tree:

```sh
python3 scripts/benchmark-builds.py \
  --baseline-source build/component-module-before --target ytonemap \
  --cmake /path/to/cmake-4.5 --ninja /path/to/ninja \
  --cxx clang++-21 --cc clang-21 --jobs 8 --runs 3
```

Omit `--target` to measure the full default build. The app-edit scenario tracks
the selected app; for the default full build it tracks `ytrace.cpp`.

## Direct interface layout measurements

Moving the 19 host API headers into their owning module interfaces preserves
the existing build graph. Comparing that cleanup with the preceding component
layout, using the same machine, toolchain, eight jobs, and three-run medians
for `ytonemap` with OpenGL disabled:

| Scenario | Header fragments | Direct `.cppm` interfaces |
| --- | ---: | ---: |
| Clean build | 2.810 s | 2.789 s |
| No-op build | 0.006 s | 0.006 s |
| App source edit | 0.377 s | 0.383 s |
| Math header edit | 0.774 s | 0.776 s |

Compile time is essentially unchanged. Scene and JSON implementation edits
remain no-op builds for this image app. The cleanup removes the redundant
header layer while retaining the implementation rebuild isolation checked
above. The [raw samples](interface-layout-build-times.json) include commands
and source fingerprints; local logs and isolated source copies are under
`build/benchmark-interface-layout/`.
