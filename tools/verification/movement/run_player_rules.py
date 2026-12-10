"""Run the parity suite using the assemblies and Mono runtime from the approved Windows player."""
import argparse
import ctypes
from contextlib import ExitStack
import os
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent


def compile_rehearsal(managed: Path, work: Path) -> Path:
    sdks = subprocess.check_output(["dotnet", "--list-sdks"], text=True).splitlines()
    installed = [re.fullmatch(r"([\d.]+) \[(.+)\]", line.strip()) for line in sdks]
    compilers = [Path(m[2]) / m[1] / "Roslyn/bincore/csc.dll" for m in installed if m]
    compiler = next((path for path in reversed(compilers) if path.is_file()), None)
    if compiler is None:
        raise RuntimeError("The installed .NET SDK has no C# compiler")
    imports = work / "Imports.cs"
    imports.write_text("global using System;\nglobal using System.IO;\nglobal using System.Linq;\nglobal using System.Collections.Generic;\n", encoding="utf-8")
    executable = work / "PlayerRules.exe"
    references = ["mscorlib", "System", "System.Core", "System.Numerics", "netstandard", "BCT.Gameplay"]
    subprocess.run(["dotnet", str(compiler), "-nologo", "-nostdlib+", "-langversion:latest", "-optimize+",
                    "-nullable:enable", "-define:SEEDED_SPORT_MATCH", "-target:exe", "-out:"+str(executable), *["-r:"+str(managed/(name+".dll")) for name in references],
                    str(imports), str(HERE/"Program.cs"), *map(str, sorted(HERE.glob("*Reference.cs")))], check=True)
    return executable


def replay(player: Path, project: Path, arguments: list[str]) -> int:
    managed = player.parent / (player.stem + "_Data") / "Managed"
    runtime = player.parent / "MonoBleedingEdge"
    assets = project / "unity/Assets"
    if not arguments:
        raise ValueError("Supply the comparison scenario and its arguments")
    with TemporaryDirectory() as temp, os.add_dll_directory(str(runtime/"EmbedRuntime")), ExitStack() as libraries:
        executable = compile_rehearsal(managed, Path(temp))
        lib = ctypes.CDLL(str(runtime/"EmbedRuntime/mono-2.0-bdwgc.dll"))
        for name, result, parameter_types in [
            ("mono_set_dirs", None, [ctypes.c_char_p, ctypes.c_char_p]),
            ("mono_set_assemblies_path", None, [ctypes.c_char_p]),
            ("mono_config_parse", None, [ctypes.c_char_p]),
            ("mono_jit_init_version", ctypes.c_void_p, [ctypes.c_char_p, ctypes.c_char_p]),
            ("mono_domain_assembly_open", ctypes.c_void_p, [ctypes.c_void_p, ctypes.c_char_p]),
            ("mono_jit_exec", ctypes.c_int, [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_int, ctypes.POINTER(ctypes.c_char_p)]),
            ("mono_jit_cleanup", None, [ctypes.c_void_p]),
        ]:
            function = getattr(lib, name)
            function.restype, function.argtypes = result, parameter_types
        lib.mono_set_dirs(os.fsencode(managed), os.fsencode(runtime/"etc"))
        lib.mono_set_assemblies_path(os.fsencode(managed))
        lib.mono_config_parse(None)
        if arguments[0] in ("--ball-drawn", "--exhibition-drawn"):
            plugins = managed.parent / "Plugins/x86_64"
            libraries.enter_context(os.add_dll_directory(str(plugins)))
            ctypes.CDLL(str(plugins / "libSkiaSharp.dll"))
            lib.mono_dllmap_insert.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_char_p, ctypes.c_char_p, ctypes.c_char_p]
            lib.mono_dllmap_insert.restype = None
            lib.mono_dllmap_insert(None, b"SkirmballApprovedDrawing", None, os.fsencode(plugins / "ChallengerDrawing.dll"), None)
        domain = lib.mono_jit_init_version(b"Skirmball rules verification", b"v4.0.30319")
        if not domain:
            raise RuntimeError("The player's Mono runtime could not initialise")
        try:
            assembly = lib.mono_domain_assembly_open(domain, os.fsencode(executable))
            if not assembly:
                raise RuntimeError("The rules rehearsal assembly could not load")
            args = [str(executable), str(assets/"Resources/Skirmball/Court.json"),
                    *arguments]
            encoded = (ctypes.c_char_p * len(args))(*(arg.encode("utf-8") for arg in args))
            return lib.mono_jit_exec(domain, assembly, len(args), encoded)
        finally:
            lib.mono_jit_cleanup(domain)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("player", type=Path)
    parser.add_argument("project", type=Path)
    parser.add_argument("scenario", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    raise SystemExit(replay(args.player.resolve(strict=True), args.project.resolve(strict=True), args.scenario))
