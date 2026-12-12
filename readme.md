# Yocto/GL: Tiny C++ Libraries for Data-Oriented Physically-based Graphics

Yocto/GL is a collection of small C++26 libraries for building
physically-based graphics algorithms released under the MIT license.
Yocto/GL is written in a deliberately data-oriented style for ease of
development and use.
Yocto/GL is split into small libraries to make code navigation easier.
See each module interface for documentation.

- `yocto/yocto_math.{h}`: fixed-size vectors, matrices, rigid frames,
  transforms
- `yocto/yocto_color.{h}`: color conversion, color adjustment,
  tone mapping functions, color grading, color maps, color spaces
- `yocto/yocto_geometry.{h}`: rays, bounding boxes,
  geometry functions, ray-primitive intersection, point-primitive overlap
- `yocto/yocto_modeling.cppm`: procedural noise, splines and modeling utilities
- `yocto/yocto_sampling.{h}`: random number generation, generation of points
  and directions, Monte Carlo utilities
- `yocto/yocto_shading.{h}`: evaluation and sampling of fresnel
  functions, bsdf lobes, transmittance lobes, phase functions
- `yocto/yocto_image.{cppm,cpp}`: simple image data type, image resizing,
  tonemapping, color correction, procedural images, procedural sun-sky
- `yocto/yocto_shape.{cppm,cpp}`: simple shape data structure, utilities
  for manipulating triangle meshes, quads meshes and line sets, computation of 
  normals and tangents, linear and Catmull-Clark subdivision, 
  procedural shapes generation, ray intersection and closest point queries
- `yocto/yocto_scene.{cppm,cpp}`: scene representation and properties
  evaluation
- `yocto/yocto_bvh.{cppm,cpp}`: ray intersection and closest point queries
  of triangle meshes, quads meshes, line sets and instances scenes using a
  two-level bounding volume hierarchy
- `yocto/yocto_trace.{cppm,cpp}`: path tracing of surfaces and hairs supporting
  area and environment illumination, microfacet GGX and subsurface scattering,
  multiple importance sampling
- `yocto/yocto_sceneio.cppm`, `yocto/yocto_sceneio*.cpp`: image, shape and scene serialization
- `yocto/yocto_modelio.{cppm,cpp}`: low-level parsing and writing for
  Ply, Obj, Stl formats
- `yocto/yocto_pbrtio.{cppm,cpp}`: low-level parsing and writing for
  Pbrt format
- `yocto/yocto_cli.{cppm,cpp}`: printing utilities and command line parsing

You can see Yocto/GL in action in the following applications written to
test the library:

- `apps/ytonemap.cpp`: image conversion and viewing
- `apps/ycolorgrade.cpp`: image color grading
- `apps/yconvert.cpp`: scene conversion
- `apps/yconverts.cpp`: shape conversion
- `apps/ytrace.cpp`: offline and interactive scene rendering
- `apps/ycutrace.cpp`: offline and interactive scene rendering with CUDA
- `apps/yview.cpp`: interactive scene viewing

Here are some test images rendered with the path tracer. More images are
included in the [project site](https://xelatihy.github.io/yocto-gl/).

![Example materials: matte, plastic, metal, glass, subsurface, normal mapping](images/features1.jpg)

![Example shapes: procedural shapes, Catmull-Clark subdivision, hairs, displacement mapping](images/features2.jpg)

![Image rendered with Yocto/GL path tracer. Model by Disney Animation Studios.](images/island.jpg)

## Design Considerations

Yocto/GL follows a "data-oriented programming model" that makes data explicit.
Data is stored in simple structs and accessed with free functions or directly.
All data is public, so we make no attempt at encapsulation.
We do this since this makes Yocto/GL easier to extend and quicker to learn,
with a more explicit data flow that is easier when writing parallel code.
Since Yocto/GL is mainly used for research and teaching,
explicit data is both more hackable and easier to understand.

Nearly all objects in Yocto/GL have value semantic. This means that everything
can be trivially copied and serialized and there is no need for memory management. 
While this has the drawback of potentially introducing spurious copies, it does
have the benefit of ensuring that no memory corruption can occur, which
turned out was a major issue for novice C++ users, even in a very small
library like this one.

In terms of code style we prefer a functional approach rather than an
object oriented one, favoring free functions to class methods. All functions
and data are defined in the `yocto` namespace so libraries can call each others
trivially.

The use of templates in Yocto was the reason for many refactoring, going
from no template to heavy template use. At this point, Yocto uses some templates
for readability. In the future, we will increase the use of templates in math
code, while keeping many APIs explicitly typed.

For error handling in IO we either return status object or an interface that
uses boolean flags and error strings. Internally exceptions are used when used
by external libraries, but otherwise no exception are used. At the moment,
exceptions are only used to report "programmer errors", namely when
preconditions or post conditions are violated in functions, just lime the
standard library does.

## License

The library is released under the MIT license. We include various external
dependencies in the distribution that each have thir own license, compatible
with the chosen one.

## Compilation

The project requires C++26 language mode and named C++ modules. It requires
CMake 4.5 or newer, Ninja 1.11 or newer, and a compiler with C++26 mode,
module dependency scanning, and installed `std` / `std.compat` module sources.
Linux builds have been checked with Clang 21.1.8 using libstdc++ 16 (including
OpenGL), Clang 21.1.8 using libc++ 21, and GCC 15.2. These compilers implement part of C++26;
this port does not require unfinished features such as reflection or contracts.
See the [Clang implementation status](https://clang.llvm.org/cxx_status.html)
and [CMake module support guide](https://cmake.org/cmake/help/v4.5/manual/cmake-cxxmodules.7.html).

Build and test the library and command-line apps without optional dependencies:

```sh
cmake --preset modules -DCMAKE_C_COMPILER=clang-21 -DCMAKE_CXX_COMPILER=clang++-21
cmake --build --preset modules --parallel 8
ctest --preset modules
```

Executables and static libraries are written to `build/modules/bin`. Each build
directory has its own outputs, so different configurations can coexist.

The library exports focused modules for math, images, shapes, scenes, rendering,
file/format I/O, CLI utilities, and viewers. `import yocto;` and the CMake
`yocto` target remain available as a compatibility umbrella for the full API.

Image-only clients can use:

```cpp
import std;
import yocto.imageio;

int main() {
  auto pixels = yocto::load_image("image.png");
  yocto::save_image("copy.png", pixels);
}
```

Link this client to `yocto_imageio`. Add `yocto_cli` when using the CLI helpers.
Set consumer targets' `CXX_SCAN_FOR_MODULES` to `ON` and `CXX_EXTENSIONS` to
`OFF`; the component supplies the C++26 language requirement and dependencies.
To build only the tonemapping app with the dependency-free module preset:

```sh
cmake --build --preset modules --target ytonemap --parallel 8
```

This builds file/image I/O, image processing, CLI utilities, the inline math
module, and the disabled-GUI interface. Scene loaders, JSON, model formats,
modeling, and tracing are outside that target's dependency graph. Building the
default `all` target still builds the entire project. OpenGL viewers have
additional rendering dependencies. See the [component guide](docs/components.md)
for the module/target map, compatibility details, and build measurements.

Apps and tests use `import std;`. Implementations that use global C names import
`std.compat`, which also exports C names such as `FILE`, `fopen`, and
`sqrt` in the global namespace. This replaces the repeated includes for
containers, algorithms, strings, filesystem, concurrency, and other standard
facilities. CMake builds the standard-library modules once per configuration
and tracks their dependencies automatically, without experimental flags.

Modules do not export macros. Headers remain for `assert`, `UINT_MAX`, `stdout`,
`SEEK_SET`, and `SEEK_END`, and for third-party C APIs. The glTF implementation
also includes `<string.h>` to work around GCC's handling of imported fortified
C wrappers. CLI output uses non-variadic standard functions and timer formatting
uses `std::format` in one compiled implementation, so app rebuilds avoid
repeated formatter code generation. This preserves GCC 15 support at the
existing Release settings.
Configuration macros such as `YOCTO_OPENGL` are supplied by CMake.

The compiler's standard-library development package must include module sources
and its metadata manifest. If the compiler discovers a misplaced manifest, pass
`-DCMAKE_CXX_STDLIB_MODULES_JSON=/path/to/correct/manifest.json` when configuring.
For the libc++ 21 package on this Linux machine, the working path is
`/usr/lib/llvm-21/lib/libc++.modules.json`. After upgrading CMake, reconfigure
with `--fresh` to refresh cached toolchain metadata.

Host API declarations, types, templates, and inline definitions live directly
in their owning `.cppm` interfaces. Compiled implementations remain in `.cpp`
files, so implementation edits do not invalidate interface consumers. Exported
C++ language-linkage blocks preserve type identity and the existing ABI.
The five math/color/geometry/sampling/shading headers are shared with CUDA;
three private I/O headers hold implementation helpers and JSON conversions.
Public constants and subdivision templates have external inline linkage so
importers can use them. All C++ targets build as C++26 modules. Ninja or Ninja Multi-Config is
required for the standard-library modules.

To compare compile times on your machine, run:

```sh
python3 scripts/benchmark-builds.py --cxx clang++-21 --cc clang-21 --jobs 8 --runs 3
```

This records clean and incremental C++26 module build times. It runs builds
sequentially, disables compiler caches,
and saves raw samples, commands, and machine information under `build/`.
Use `--cmake /path/to/cmake` if CMake 4.5 is not the default executable.
Add `--target ytonemap` to measure a selected app and its dependencies.
The [initial build-time comparison](docs/build-times.md) preserves measurements
of the earlier header and module configurations. Add `--opengl` to include the
OpenGL dependencies and implementation.

Scene I/O is split into independent image, mesh, scene-format, current JSON,
and legacy JSON implementation files. This lets Ninja compile the expensive
work in parallel and confines the JSON dependency to the JSON implementation.
Release optimization settings remain unchanged. See the
[build optimization comparison](docs/build-optimization.md) for before/after
measurements. To benchmark a saved source tree against the current tree, use
`--baseline-source /path/to/previous/source` with the benchmark script; both
trees are then built as C++26 modules with identical settings. The script also
measures a JSON implementation edit separately from common-header changes.
The [current module build comparison](docs/build-optimization-cli.md) measures
the compiled timer formatter and build scheduling changes against the
committed port, including standard-library imports.

CUDA device code continues to use headers and CUDA C++17, separately from the
C++26 host build. CUDA/OptiX, Embree, OIDN, macOS, and Windows configurations
have not been validated as part of this port.

Yocto/GL required dependencies are included in the distribution and do not
need to be installed separately.

Yocto/GL optionally supports building OpenGL demos. OpenGL support is enabled
by defining the cmake option `YOCTO_OPENGL`. 
OpenGL dependencies are included in this repo.

Yocto/GL optionally supports the use of Intel's Embree for ray casting.
See the main CMake file for how to link to it. Embree support is enabled by
defining the cmake option `YOCTO_EMBREE`. Embree needs to be installed separately.

Yocto/GL optionally supports the use of Intel's Open Image Denoise for denoising.
See the main CMake file for how to link to it. Open Image Denoise support
is enabled by defining the cmake option `YOCTO_DENOISE`.
OIDN needs to be installed separately.
