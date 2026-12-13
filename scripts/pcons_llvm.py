"""Two-phase LLVM module compilation for the pinned pcons toolchain."""

import sys
from dataclasses import replace
from pathlib import Path

from pcons.core.subst import NodeVar, SourcePath, TargetPath
from pcons.toolchains.cxx_module_scanner import (
    collect_module_scopes,
    merge_scan_compile_flags,
)
from pcons.toolchains.llvm import LlvmToolchain
from pcons.tools.toolchain import toolchain_registry


def _backend_flags(flags):
    result = []
    iterator = iter(flags)
    for flag in iterator:
        if flag == "-x":
            next(iterator)
        elif flag != "-fmodules-reduced-bmi" and not flag.startswith("-stdlib="):
            result.append(flag)
    return result


def _split_object(project, env, obj, flags, command):
    """Keep archive inputs unchanged and give the frontend its own edge."""
    original = obj._build_info
    frontend = project._node(obj.path.with_suffix(".full.pcm"))
    frontend.explicit_deps = list(obj.explicit_deps)
    frontend.implicit_deps = list(obj.implicit_deps)
    frontend.order_only_deps = list(obj.order_only_deps)
    obj.explicit_deps = []
    obj.implicit_deps = []
    obj.order_only_deps = []
    frontend._build_info = {
        **original,
        "command": command,
        "command_var": "bmicmd",
        "outputs": {"full_bmi": {"path": frontend.path, "implicit": False}},
        "vars": dict(original.get("vars") or {}),
    }
    obj._build_info = {
        "tool": "cxx",
        "command_var": "bmiobjcmd",
        "env": env,
        "sources": [frontend],
        "outputs": {"obj": {"path": obj.path, "implicit": False}},
        "command": [
            str(env.cxx.cmd),
            *_backend_flags(flags),
            "-x",
            "pcm",
            "-c",
            SourcePath(),
            "-o",
            TargetPath(),
        ],
    }
    env.register_node(frontend)
    return frontend


class EarlyLlvmToolchain(LlvmToolchain):
    def after_resolve(self, project, source_obj_by_language):
        super().after_resolve(project, source_obj_by_language)
        rel = project.top_path_resolver.path_text
        originals = {}
        scopes = collect_module_scopes(project, source_obj_by_language, self)
        for scope in scopes:
            env = scope.env
            for _, obj, module_suffix in scope.pairs:
                if not module_suffix or obj in originals.values():
                    continue
                info = obj._build_info
                flags = merge_scan_compile_flags(env.cxx.flags, info.get("context"))
                backend_flags = list(env.cxx.flags)
                for flag in getattr(info.get("context"), "flags", ()):
                    if flag not in backend_flags:
                        backend_flags.append(flag)
                frontend = _split_object(
                    project,
                    env,
                    obj,
                    backend_flags,
                    [
                        str(env.cxx.cmd),
                        *flags,
                        NodeVar("CXX_MODMAPREF"),
                        "-MD",
                        "-MF",
                        TargetPath(suffix=".d"),
                        "--precompile",
                        "-o",
                        TargetPath(),
                        SourcePath(),
                    ],
                )
                frontend._build_info["vars"]["CXX_MODMAPREF"] = (
                    "@" + rel(frontend.path, built=True) + ".modmap"
                )
                runner = Path(__file__).with_name("pcons_module_backend.py")
                modmap = project._node(Path(str(frontend.path) + ".modmap"))
                obj.depends(modmap, project._node(runner))
                obj._build_info["command"] = [
                    sys.executable,
                    runner,
                    rel(modmap.path, built=True),
                    *obj._build_info["command"],
                ]
                originals[frontend] = obj
                # The archive's input list aliases the original intermediates.
                # Keep its inputs restricted to the existing object nodes.
                scope.target.intermediate_nodes = [
                    *scope.target.intermediate_nodes,
                    frontend,
                ]

        # Reuse pcons's scanner and dependency collation. Only the frontend
        # consumes source files; object generation consumes its full BMI.
        wrapped = {}
        for target in project.targets:
            for index, scanner in enumerate(target._scanners):
                if scanner.name != "cxx-modules":
                    continue
                if scanner not in wrapped:

                    def scan_vars(env, sources, node, original=scanner):
                        values = original.scan_vars(
                            env, sources, originals.get(node, node)
                        )
                        values["SCAN_OBJ"] = rel(node.path, built=True)
                        return values

                    def edge_extra(env, sources, node, original=scanner):
                        return original.edge_extra(
                            env, sources, originals.get(node, node)
                        )

                    wrapped[scanner] = replace(
                        scanner, scan_vars=scan_vars, edge_extra=edge_extra
                    )
                target._scanners[index] = wrapped[scanner]

        # libc++ has little object-generation work. Keep it in one step,
        # while reducing its interface for all project consumers.
        for env in project.environments:
            for obj in list(env.created_nodes):
                info = getattr(obj, "_build_info", None)
                if info and info.get("command_var") == "stdmodcmd":
                    info["command"].insert(1, "-fmodules-reduced-bmi")


def llvm_toolchain():
    entry = toolchain_registry.get("llvm")
    assert entry is not None
    toolchain = EarlyLlvmToolchain()
    toolchain._tools = entry.create_toolchain().tools
    return toolchain
