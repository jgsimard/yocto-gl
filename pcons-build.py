"""Yocto/GL C++26 module build."""

import shutil
import subprocess

import click
from pcons import Project, get_platform, get_var, get_variant
from pcons.core.errors import ConfigureError

from scripts.pcons_backends import cuda_backend, gui_backend, sdk_library
from scripts.pcons_dependencies import dependencies
from scripts.pcons_llvm import llvm_toolchain
from scripts.pcons_tidy import run_tidy

project = Project("yocto_gl")
platform = get_platform()
toolchain = get_var("TOOLCHAIN", "msvc" if platform.is_windows else "llvm")
if toolchain not in ("llvm", "msvc", "clang-cl"):
    raise ConfigureError("TOOLCHAIN must be llvm, msvc, or clang-cl")
msvc = toolchain in ("msvc", "clang-cl")
env = project.Environment(
    toolchain=llvm_toolchain() if toolchain == "llvm" else toolchain
)
defaults = {"llvm": ("clang-21", "clang++-21")}
cc, cxx = defaults.get(toolchain, (str(env.cc.cmd), str(env.cxx.cmd)))
env.cc.cmd = get_var("CC", cc if shutil.which(cc) else str(env.cc.cmd))
env.cxx.cmd = get_var("CXX", cxx if shutil.which(cxx) else str(env.cxx.cmd))
if not msvc:
    env.link.cmd = env.cxx.cmd
variant = get_variant("release")
env.set_variant(variant)
# Retain the project's Release optimization level (pcons defaults to -O2).
if variant == "release" and not msvc:
    for compiler in (env.cc, env.cxx):
        compiler.flags = [flag for flag in compiler.flags if flag != "-O2"] + ["-O3"]
env.cxx.set_standard(17)
if toolchain == "llvm":
    env.cxx.flags.append("-stdlib=libc++")
    env.link.flags.append("-stdlib=libc++")
if msvc:
    env.cc.defines.append("_CRT_SECURE_NO_WARNINGS")
    env.cxx.defines.append("_CRT_SECURE_NO_WARNINGS")
    env.cxx.flags.append("/EHsc")
env.cc.flags.extend(get_var("CFLAGS", []))
env.cxx.flags.extend(get_var("CXXFLAGS", []))
env.link.flags.extend(get_var("LDFLAGS", []))
env.runtime_directory = "bin"
env.archive_directory = "bin"
features = {
    name: get_var(f"YOCTO_{name}", name == "OPENGL")
    for name in ("OPENGL", "EMBREE", "DENOISE", "CUDA")
}


def codec_library(name, sources, dependency):
    library = project.StaticLibrary(name, env, sources=sources)
    library.set_option("pic", False)
    library.link(dependency)
    return library


packages = dependencies(project, env, features["OPENGL"])
stb = codec_library("stb_image", ["libs/yocto/ext/stb_image.cpp"], packages["stb"])
gltf = packages["cgltf"]

host = env.clone()
host.cxx.flags = [
    flag for flag in host.cxx.flags if not flag.startswith(("-std=", "/std:"))
]
host.cxx.set_standard(26)
host.cxx.modules = True
host.cxx.includes.extend(["libs", "libs/yocto/ext"])
host.cxx.defines.extend(
    f"YOCTO_{name}" for name, enabled in features.items() if enabled
)
if platform.is_linux:
    host.link.libs.extend(["pthread", "m"])
    host.link.flags.append("-Wl,--as-needed")
    if toolchain == "llvm":
        host.link.flags.append("-fuse-ld=lld")
if toolchain == "llvm":
    host.cxx.flags.extend(
        [
            "-Wall",
            "-Wextra",
            "-Wpedantic",
            "-Wconversion",
            "-Wshadow",
            "-Wnon-virtual-dtor",
            "-Woverloaded-virtual",
            "-Wformat=2",
            "-Wimplicit-fallthrough",
            "-Wnull-dereference",
            "-Wcast-align",
            "-Wcast-qual",
            "-Wdouble-promotion",
            "-Wswitch-enum",
            "-Wunreachable-code-aggressive",
            "-Wundef",
            "-Werror",
            "-fmodules-reduced-bmi",
        ]
    )
components = {}


def component(name, sources=(), public=(), private=(), includes=()):
    library = project.StaticLibrary(
        f"yocto_{name}",
        host,
        sources=[
            f"libs/yocto/yocto_{name}.cppm",
            *(f"libs/yocto/{source}" for source in sources),
        ],
    )
    library.set_option("pic", False)
    library.link(*(components[dependency] for dependency in public))
    library.link_private(*private)
    library.private.include_dirs.extend(includes)
    components[name] = library
    return library


component("math")
component("image", ["yocto_image.cpp"], ["math"], [stb])
component(
    "shape", ["yocto_shape.cpp", "yocto_modeling.cppm", "yocto_modeling.cpp"], ["image"]
)
component("scene", ["yocto_scene.cpp"], ["shape"])
component("bvh", ["yocto_bvh.cpp"], ["scene"])
component("ebvh", ["yocto_ebvh.cpp"], ["bvh"])
if features["EMBREE"]:
    components["ebvh"].link_private(
        sdk_library(project, host, "EMBREE", "embree4/rtcore.h", "embree4")
    )
component("trace", ["yocto_trace.cpp"], ["ebvh"])
if features["DENOISE"]:
    oidn = sdk_library(
        project, host, "OIDN", "OpenImageDenoise/oidn.hpp", "OpenImageDenoise"
    )
    components["trace"].link_private(oidn)
component("fileio", ["yocto_fileio.cpp"])
component(
    "modelio",
    [
        "yocto_modelio_detail.cppm",
        "yocto_modelio_parse.cpp",
        "yocto_modelio_ply.cpp",
        "yocto_modelio_obj.cpp",
        "yocto_modelio_stl.cpp",
    ],
    private=[packages["fast_float"]],
)
component(
    "pbrtio",
    ["yocto_pbrtio_detail.cppm", "yocto_pbrtio_load.cpp", "yocto_pbrtio_save.cpp"],
    ["modelio"],
)
component(
    "imageio",
    ["yocto_sceneio_image.cpp"],
    ["image", "fileio"],
    [stb, packages["openexr"], packages["imath_config"]],
)
component(
    "shapeio", ["yocto_shapeio.cpp"], ["shape", "fileio"], [components["modelio"]]
)
component("textureio", ["yocto_sceneio_texture.cpp"], ["scene", "imageio"])
component(
    "sceneio",
    [
        "yocto_sceneio_json.cpp",
        "yocto_sceneio_formats.cpp",
        "yocto_sceneio_gltf.cpp",
        "yocto_sceneio_shape.cpp",
        "yocto_sceneio.cpp",
    ],
    ["scene", "imageio", "shapeio", "textureio"],
    [components["modelio"], components["pbrtio"], gltf, packages["yyjson"]],
)
component("cli", ["yocto_cli.cpp"])
component(
    "diagram",
    ["yocto_diagram.cpp"],
    ["scene"],
    [components[name] for name in ("bvh", "shapeio", "textureio")],
)
component("cutrace", ["yocto_cutrace.cpp"], ["trace"])
if features["CUDA"]:
    cuda = cuda_backend(project, env)
    components["cutrace"].link(*cuda)
    if features["DENOISE"]:
        components["cutrace"].link_private(oidn)
component(
    "gui",
    ["yocto_gui.cpp", *(["yocto_gui_gl.cppm"] if features["OPENGL"] else [])],
    ["image"],
)
component("rendergui", ["yocto_rendergui.cpp"], ["gui", "trace"])
if features["OPENGL"]:
    components["gui"].link_private(*gui_backend(project, env, packages))
    components["rendergui"].link_private(
        components["cutrace"], components["cli"], packages["glad"]
    )
project.Alias("yocto_modeling", components["shape"])
umbrella = project.StaticLibrary("yocto", host, sources=["libs/yocto/yocto.cppm"])
umbrella.set_option("pic", False)
umbrella.link(*components.values())

app_dependencies = {
    "ytonemap": ("imageio", "cli", "gui"),
    "ycolorgrade": ("imageio", "cli", "gui"),
    "ytrace": ("sceneio", "trace", "cli", "rendergui"),
    "yview": ("sceneio", "rendergui", "cli"),
    "yimdiff": ("imageio", "cli"),
    "yimalpha": ("imageio", "cli"),
    "yconvert": ("sceneio", "cli"),
    "yconverts": ("shapeio", "cli"),
    "ysamples": ("shapeio", "cli"),
}
apps = {}
if features["CUDA"]:
    app_dependencies["ycutrace"] = ("sceneio", "cutrace", "cli", "rendergui")
if get_var("YOCTO_APPS", True):
    for name, required_components in app_dependencies.items():
        app = project.Program(name, host, sources=[f"apps/{name}.cpp"])
        app.link(*(components[dependency] for dependency in required_components))
        apps[name] = app

if "ytrace" in apps:

    @project.cli_command("yocto", context_settings={"ignore_unknown_options": True})
    @click.argument("args", nargs=-1, type=click.UNPROCESSED)
    def run_yocto(args):
        """Build and launch ytrace; extra arguments are passed to the renderer."""
        arguments = list(args) or [
            "--interactive",
            "--scene",
            "tests/features1/features1.json",
        ]
        subprocess.run(
            [str(apps["ytrace"].output_nodes[0].path), *arguments],
            cwd=project.root_dir,
            check=True,
        )

    run_yocto.depends(apps["ytrace"])

tests = []
if get_var("YOCTO_TESTING", True):
    test_cases = [
        ("yocto_modeling_component", ["modeling.cpp"], [components["shape"]]),
        ("yocto_smoke", ["smoke.cpp", "module_client.cpp"], [umbrella]),
        (
            "yocto_sceneio",
            ["sceneio.cpp"],
            [components["sceneio"], components["modelio"]],
        ),
        ("yocto_parallel", ["parallel.cpp"], [components["sceneio"]]),
        (
            "yocto_image_component",
            ["image_component.cpp"],
            [components["imageio"], components["cli"]],
        ),
    ]
    for name, sources, libraries in test_cases:
        program = project.Program(
            f"{name}_test", host, sources=[f"tests/cpp/{source}" for source in sources]
        )
        program.link(*libraries)
        project.Test(name, program)
        tests.append(program)

if toolchain == "llvm":

    @project.cli_command("tidy")
    @click.option("-j", "--jobs", type=click.IntRange(min=1), default=None)
    @click.option("--clang-tidy", "tidy_tool", envvar="CLANG_TIDY", default="")
    def tidy(jobs, tidy_tool):
        """Check Yocto sources and module interfaces with clang-tidy."""
        run_tidy(
            project.root_dir, project.build_dir, str(host.cxx.cmd), tidy_tool, jobs
        )

    tidy.depends(umbrella, *apps.values(), *tests)

project.Default(*components.values(), umbrella, *apps.values(), *tests)
