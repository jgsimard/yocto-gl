"""Pinned third-party dependencies consumed by the pcons build."""

from typing import TYPE_CHECKING

from conan import ConanFile

if TYPE_CHECKING:
    from conan.internal.model.conf import Conf
    from conan.internal.model.requires import Requirements


class YoctoDependencies(ConanFile):
    if TYPE_CHECKING:
        # Conan initializes these attributes before invoking recipe methods.
        requires: Requirements
        conf: Conf

    settings = "os", "arch", "compiler", "build_type"
    default_options = {
        "glfw/*:with_wayland": False,
        "glad/*:gl_profile": "compatibility",
        "glad/*:gl_version": "3.3",
        "glad/*:extensions": "",
    }

    def requirements(self):
        self.requires("stb/cci.20261021")
        self.requires("nlohmann_json/3.12.0")
        self.requires("fast_float/8.4.0")
        self.requires("cgltf/1.15")
        self.requires("tinyexr/1.0.7")
        self.requires("miniz/3.1.1", override=True)
        if self.conf.get("user.yocto:opengl", default=True, check_type=bool):
            self.requires("glfw/3.4")
            self.requires("glad/2.0.8")
            self.requires("imgui/1.93.1")

    def generate(self):
        # ImGui backend sources are shipped with the package, not its core library.
        import json
        from pathlib import Path

        resources = {
            name: str(self.dependencies[name].package_folder)
            for name in ("imgui",)
            if name in self.dependencies
        }
        Path(self.generators_folder, "yocto-resources.json").write_text(
            json.dumps(resources)
        )
