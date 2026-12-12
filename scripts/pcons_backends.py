"""Optional GUI and rendering SDK targets for the pcons build."""

import os
import shutil
import sys
import sysconfig
from pathlib import Path

from pcons import ImportedTarget, get_platform, get_var
from pcons.core.errors import ConfigureError


def sdk_library(project, env, option, header, library):
    """Find a shared SDK in an explicit prefix or standard installation paths."""
    explicit = get_var(f"{option}_ROOT", "")
    prefixes = (
        [Path(explicit).expanduser().absolute()]
        if explicit
        else [
            Path("/usr/local"),
            Path("/usr"),
            Path("/opt/homebrew"),
            Path(os.environ.get("ProgramFiles", "C:/Program Files"))
            / "Intel"
            / library,
        ]
    )
    include = next(
        (
            prefix / "include"
            for prefix in prefixes
            if (prefix / "include" / header).is_file()
        ),
        None,
    )
    multiarch = sysconfig.get_config_var("MULTIARCH") or ""
    directories = [
        prefix / suffix
        for prefix in prefixes
        for suffix in ("lib", "lib64", "lib/x64", f"lib/{multiarch}")
    ]
    platform = get_platform()
    filename = (
        f"{library}.lib"
        if platform.is_windows
        else f"lib{library}{platform.shared_lib_suffix}"
    )
    binary = next(
        (
            directory / filename
            for directory in directories
            if (directory / filename).is_file()
        ),
        None,
    )
    if include is None or binary is None:
        raise ConfigureError(
            f"{option} SDK not found: set {option}_ROOT to a prefix containing include/{header} and {filename}"
        )
    target = ImportedTarget(library, env=env, project=project)
    target.public.include_dirs.append(include)
    target.public.link_dirs.append(binary.parent)
    target.public.link_libs.append(library)
    if not platform.is_windows:
        target.public.link_flags.append(f"-Wl,-rpath,{binary.parent}")
    return target


def gui_backend(project, env, packages):
    """Compile the two ImGui backends shipped in Conan's resource directory."""
    bindings = packages["imgui_bindings"]
    backend = project.StaticLibrary(
        "imgui_backends",
        env,
        sources=[bindings / "imgui_impl_glfw.cpp", bindings / "imgui_impl_opengl3.cpp"],
    )
    if get_platform().is_macos:
        backend.add_sources(["libs/yocto/ext/glfw_cocoa.m"])
    backend.set_option("pic", False)
    backend.private.defines.append("IMGUI_IMPL_OPENGL_LOADER_GLAD")
    backend.public.include_dirs.append(bindings)
    backend.link(*(packages[name] for name in ("imgui", "glfw3", "glad")))
    return [backend, packages["glad"]]


def cuda_backend(project, env):
    """Compile CUDA C++17 PTX and embed it in a C object for the host linker."""
    platform = get_platform()
    root = get_var("CUDA_ROOT", os.environ.get("CUDA_PATH", ""))
    default_nvcc = (
        str(Path(root) / "bin" / ("nvcc.exe" if platform.is_windows else "nvcc"))
        if root
        else "nvcc"
    )
    nvcc = shutil.which(get_var("NVCC", default_nvcc))
    if nvcc is None:
        raise ConfigureError("CUDA enabled: set NVCC to the CUDA toolkit compiler")
    toolkit = Path(root or Path(nvcc).resolve().parent.parent).expanduser().absolute()
    if not (toolkit / "include/cuda.h").is_file():
        raise ConfigureError(
            "CUDA enabled: set CUDA_ROOT to a toolkit containing include/cuda.h"
        )
    optix_root = get_var("OPTIX_ROOT", os.environ.get("OptiX_INSTALL_DIR", ""))
    optix = Path(optix_root).expanduser().absolute() / "include"
    if not (optix / "optix.h").is_file():
        raise ConfigureError(
            "CUDA enabled: set OPTIX_ROOT (or OptiX_INSTALL_DIR) to the OptiX SDK prefix"
        )
    cuda = ImportedTarget("cuda_sdk", env=env, project=project)
    cuda.public.include_dirs.extend([toolkit / "include", optix])
    cuda.public.link_dirs.extend(
        [toolkit / "lib64", toolkit / "lib/x64", toolkit / "lib"]
    )
    cuda.public.link_libs.extend(["cuda", "cudart_static"])
    if platform.is_linux:
        cuda.public.link_dirs.append(toolkit / "lib64/stubs")
        cuda.public.link_libs.extend(["dl", "rt", "pthread"])
    ptx = env.Command(
        target="generated/yocto_cutrace.ptx",
        source="libs/yocto/yocto_cutrace.cu",
        command=[
            nvcc,
            "--ptx",
            "--std=c++17",
            "-lineinfo",
            "--expt-relaxed-constexpr",
            f"--gpu-architecture={get_var('CUDA_ARCH', 'compute_75')}",
            "-I",
            str(optix),
            "-MD",
            "-MF",
            "$TARGET.d",
            "-o",
            "$TARGET",
            "$SOURCE",
        ],
        depfile="generated/yocto_cutrace.ptx.d",
        deps_style="gcc",
        name="yocto_cutrace_ptx",
    )
    embedded = env.Command(
        target="generated/yocto_cutrace_device.c",
        source=ptx,
        command=[
            sys.executable,
            project.root_dir / "scripts/embed-ptx.py",
            "$SOURCE",
            "$TARGET",
        ],
        depends=project.root_dir / "scripts/embed-ptx.py",
        restat=True,
        name="yocto_cutrace_embed",
    )
    device = project.StaticLibrary("yocto_cutrace_device", env, sources=[embedded])
    device.set_option("pic", False)
    return [cuda, device]
