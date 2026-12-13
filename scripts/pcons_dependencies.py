"""Install the locked Conan graph and expose its libraries to pcons."""

import hashlib
import json
from pathlib import Path

from pcons import get_var
from pcons.core.errors import ConfigureError
from pcons.packages.finders import ConanFinder


def _fix_glfw_pkgconfig(path: Path) -> bool:
    """Keep GLFW 3.4's runtime-loaded platform libraries out of its link flags."""
    if not path.is_file():
        return False
    original = path.read_text()
    if "Version: 3.4" not in original.splitlines():
        return False
    # Conan 2.35 PkgConfigDeps treats GLFW's empty cpp_info.requires as a
    # request to link every dependency, including the entire Xorg package.
    # GLFW 3.4 loads those libraries dynamically; retain its own link flags.
    corrected = "".join(
        line
        for line in original.splitlines(keepends=True)
        if not line.startswith(("Requires:", "Requires.private:"))
    )
    if corrected == original:
        return False
    path.write_text(corrected)
    return True


def dependencies(project, env, opengl):
    root = project.root_dir
    lock = root / "conan.lock"
    if not lock.is_file():
        raise ConfigureError(
            "Missing conan.lock: restore the project's pinned dependency lockfile"
        )
    # A lockfile revision change must not reuse metadata from an older graph.
    digest = hashlib.sha256(lock.read_bytes() + str(opengl).encode()).hexdigest()[:12]
    finder = ConanFinder(
        conanfile=root / "conanfile.py",
        output_folder=project.build_dir / "deps" / digest,
    )
    finder.set_profile_conf("user.yocto:opengl", opengl)
    finder.set_profile_conf("tools.cmake.cmaketoolchain:generator", "Ninja")
    finder.set_profile_conf(
        "tools.build:compiler_executables",
        {"c": str(env.cc.cmd), "cpp": str(env.cxx.cmd)},
    )
    for option, keys in (
        ("CFLAGS", ("tools.build:cflags",)),
        ("CXXFLAGS", ("tools.build:cxxflags",)),
        ("LDFLAGS", ("tools.build:exelinkflags", "tools.build:sharedlinkflags")),
    ):
        flags = get_var(option, [])
        if flags:
            for key in keys:
                finder.set_profile_conf(key, flags)
    if get_var("CONAN_INSTALL_SYSTEM_DEPS", False):
        finder.set_profile_conf("tools.system.package_manager:mode", "install")
        finder.set_profile_conf("tools.system.package_manager:sudo", True)
    if "-stdlib=libc++" in env.cxx.flags:
        finder.set_profile_setting("compiler.libcxx", "libc++")
    finder.sync_profile(env=env)
    packages = finder.install()
    if opengl and _fix_glfw_pkgconfig(finder.pkgconfig_dir / "glfw3.pc"):
        # Reparse the corrected files through pcons's public API. This also
        # repairs existing build directories without reinstalling packages.
        packages = finder.install()
    project.add_package_finder(finder)
    project.add_configure_dependency(root / "conanfile.py")
    project.add_configure_dependency(lock)

    def package(name):
        if name not in packages:
            raise ConfigureError(f"Locked Conan graph does not provide {name}")
        return project.find_package(name, env=env)

    targets = {name: package(name) for name in ("yyjson", "fast_float", "cgltf", "stb")}
    targets["openexr"] = package("OpenEXR-openexr_openexrcore")
    # OpenEXRCore's configuration header includes ImathConfig.h.
    targets["imath_config"] = package("Imath-imath_config")
    if opengl:
        targets.update({name: package(name) for name in ("glfw3", "glad", "imgui")})
        resources = json.loads(
            (finder.pkgconfig_dir / "yocto-resources.json").read_text()
        )
        targets["imgui_bindings"] = Path(resources["imgui"]) / "res/bindings"
    return targets
