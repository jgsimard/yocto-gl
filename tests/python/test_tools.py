"""Regression checks for the standalone scene utilities."""

import importlib.util
import json
import os
import tempfile
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path
from unittest.mock import patch

from click.testing import CliRunner
from pcons.packages.finders import ConanFinder

from scripts.pcons_dependencies import _fix_glfw_pkgconfig
from scripts.yocto_apps import ROOT, app_command


def load_script(name):
    spec = importlib.util.spec_from_file_location(name, ROOT / "scripts" / f"{name}.py")
    assert spec is not None and spec.loader is not None
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class SvgTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.svg = load_script("svgmap")

    def feature(self, kind, coordinates):
        return {
            "type": "FeatureCollection",
            "features": [
                {
                    "type": "Feature",
                    "geometry": {"type": kind, "coordinates": coordinates},
                }
            ],
        }

    def test_polygon_bounds_use_all_vertices(self):
        geometry = self.feature("Polygon", [[[11, 41], [12, 42], [10, 40], [11, 41]]])
        with patch.object(self.svg, "project", return_value=(0, 0)) as project:
            self.svg.geojson_to_svg(geometry)
        self.assertEqual(project.call_args.args[1], (11, 41))

    def test_line_bounds_and_center_are_independent(self):
        geometry = self.feature("LineString", [[10, 40], [12, 42]])
        center = [1.0, 2.0]
        with patch.object(self.svg, "project", return_value=(0, 0)) as project:
            self.svg.geojson_to_svg(geometry)
            self.assertEqual(project.call_args.args[1], (11, 41))
            self.svg.geojson_to_svg(geometry, center=center)
            self.assertEqual(project.call_args.args[1], center)
        self.assertEqual(center, [1.0, 2.0])
        self.assertEqual(
            self.svg.geojson_to_svg(geometry), self.svg.geojson_to_svg(geometry)
        )

    def test_json_filename_and_invalid_input(self):
        runner = CliRunner()
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "map.json").write_text(
                json.dumps(self.feature("LineString", [[10, 40], [12, 42]]))
            )
            result = runner.invoke(
                self.svg.run, [str(root / "map.json"), str(root / "map.svg")]
            )
            self.assertEqual(result.exit_code, 0, result.output)
            self.assertIsNotNone(
                ET.parse(root / "map.svg")
                .getroot()
                .find("{http://www.w3.org/2000/svg}polyline")
            )
            (root / "bad.json").write_text("{}")
            result = runner.invoke(
                self.svg.run, [str(root / "bad.json"), str(root / "bad.svg")]
            )
            self.assertNotEqual(result.exit_code, 0)
            self.assertFalse((root / "bad.svg").exists())


class DependencyTests(unittest.TestCase):
    def test_glfw_runtime_dependencies_are_not_linked(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            path = root / "glfw3.pc"
            path.write_text(
                "Name: glfw3\nVersion: 3.4\n"
                "Libs: -lglfw3 -lm -lpthread -ldl -lrt\nCflags: -I/glfw/include\n"
                "Requires: xorg\nRequires.private: opengl\n"
            )
            (root / "xorg.pc").write_text("Name: xorg\nLibs: -lSM\n")
            (root / "opengl.pc").write_text("Name: opengl\nLibs: -lGL\n")
            original = ConanFinder(output_folder=root).find("glfw3")
            self.assertIsNotNone(original)
            assert original is not None
            self.assertIn("SM", original.libraries)
            self.assertTrue(_fix_glfw_pkgconfig(path))
            corrected = ConanFinder(output_folder=root).find("glfw3")
            self.assertIsNotNone(corrected)
            assert corrected is not None
            self.assertEqual(corrected.libraries, ["glfw3", "m", "pthread", "dl", "rt"])
            self.assertEqual(corrected.include_dirs, ["/glfw/include"])
            self.assertFalse(_fix_glfw_pkgconfig(path))

    def test_older_glfw_keeps_its_link_dependencies(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "glfw3.pc"
            original = "Version: 3.3.8\nLibs: -lglfw3\nRequires: opengl xorg\n"
            path.write_text(original)
            _fix_glfw_pkgconfig(path)
            self.assertEqual(path.read_text(), original)


class ApplicationTests(unittest.TestCase):
    def test_build_path_and_arguments_with_spaces(self):
        with tempfile.TemporaryDirectory() as directory:
            build = Path(directory) / "build with spaces"
            binary = build / "bin" / ("yconvert.exe" if os.name == "nt" else "yconvert")
            binary.parent.mkdir(parents=True)
            binary.touch()
            with patch.dict(os.environ, {"YOCTO_BUILD_DIR": str(build)}):
                command = app_command("yconvert", "--scene", "scene with spaces.json")
            self.assertEqual(
                command, [str(binary.resolve()), "--scene", "scene with spaces.json"]
            )

    def test_missing_executable_reports_configuration(self):
        with tempfile.TemporaryDirectory() as directory:
            with self.assertRaisesRegex(FileNotFoundError, "YOCTO_BUILD_DIR"):
                app_command("yconvert", build_dir=directory)


if __name__ == "__main__":
    unittest.main()
