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

Yocto/GL uses C++26 named modules, Python 3.14, pcons 0.34.0, and Ninja 1.11 or newer.
Install uv and Clang 21 with libc++ module sources and lld, or a current MSVC
toolchain on Windows.

uv manages the Python 3.14 tools in the local `.venv`, using `pyproject.toml`
and `uv.lock`. Builds use automatic parallelism; pass `-j N` to override it.

```sh
uv run pcons -B build/release
uv run pcons test -B build/release --no-build -V
```

To build and open the bundled example:

```sh
uv run pcons run -B build/release yocto
```

Pass renderer arguments after `yocto` to choose a scene or render to a file.

For commit checks, install [prek](https://prek.j178.dev/) and run
`prek install` once per checkout. Hooks run clang-format on C++ sources, headers,
and module files, plus Ruff lint fixes, Ruff formatting, and ty for Python.
Run `prek run --all-files` to check the whole repository.

For C++ static analysis, install clang-tidy matching your Clang toolchain
(`clang-tidy-21` on Ubuntu), then run `uv run pcons run -B build/release tidy`.
This builds the required modules and checks Yocto sources and module interfaces.
The same checks run in Ubuntu CI and fail on findings.

Run scene utilities in an isolated environment with
`uv run --group dev python scripts/scenes.py --help`.
They use `build/release/bin` by default; set `YOCTO_BUILD_DIR` for another build.

Executables and component archives are written to `build/release/bin`.
OpenGL viewers are enabled by default; use `YOCTO_OPENGL=OFF` for a CPU-only
build. Conan installs the pinned dependencies from `conanfile.py` and
`conan.lock` into its cache, including stb. Package recipes may use CMake
internally. Embree, OIDN, and CUDA/OptiX remain optional SDK dependencies.
On Linux, `CONAN_INSTALL_SYSTEM_DEPS=ON` lets Conan install missing native GUI
development packages through sudo; otherwise it checks and reports them.

```sh
uv run pcons -B build/cpu YOCTO_OPENGL=OFF ytonemap
uv run pcons -B build/debug --variant debug YOCTO_OPENGL=OFF
```

The library exports focused modules for math, images, shapes, scenes,
rendering, file/format I/O, CLI utilities, and viewers. Import just the needed
components, or use `import yocto;` and link the `yocto` umbrella target for the
complete API. Standard-library facilities use `import std;` or `std.compat`.
Modules do not export macros, so macro and third-party C API headers remain
where needed.

Public declarations, types, templates, and inline definitions live in `.cppm`
interfaces. Compiled implementations remain in `.cpp` files, preserving
implementation rebuild isolation. Five math headers are shared with the CUDA
C++17 device source; three private I/O headers contain implementation helpers
and JSON conversions.

To measure current build times:

```sh
uv run python scripts/benchmark-builds.py --runs 3 --target ytonemap
```
