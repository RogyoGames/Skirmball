"""Use the existing Windows test application's stable path when it contains the requested build."""
import filecmp
from pathlib import Path
import sys


def test_client(executable: Path) -> Path:
    executable = executable.resolve(strict=True)
    root = Path(__file__).resolve().parents[2]
    if executable.name.lower() != "skirmball.exe" or not executable.is_relative_to(root / "builds/game/windows/local"):
        return executable
    archive = executable.parents[3]
    stage = root / "unreal/Saved/StagedBuilds/Windows"
    relative = executable.relative_to(archive)
    if not (stage / relative).is_file():
        return executable
    # Unreal's manifests identify the loose files in a cook. The containers carry the packaged game content.
    manifests = ["Manifest_NonUFSFiles_Win64.txt", "Manifest_UFSFiles_Win64.txt"]
    containers = Path("Skirmball/Content/Paks")
    for folder in (archive, stage):
        if not (folder / containers).is_dir() or any(not (folder / name).is_file() for name in manifests):
            return executable
    if {p.name for p in (stage / containers).iterdir()} != {p.name for p in (archive / containers).iterdir()}:
        return executable
    inputs = [Path(name) for name in manifests]
    inputs.extend(p.relative_to(archive) for p in (archive / containers).iterdir() if p.is_file())
    for line in (archive / manifests[0]).read_text(encoding="utf-8-sig").splitlines():
        name = Path(line.split("\t", 1)[0])
        if name.is_absolute() or ".." in name.parts:
            raise ValueError(f"Unexpected staged manifest path {name}")
        inputs.append(name)
    for name in inputs:
        source, candidate = archive / name, stage / name
        if not source.is_file() or not candidate.is_file() or not filecmp.cmp(source, candidate, shallow=False):
            return executable
    return stage / relative


if __name__ == "__main__":
    print(test_client(Path(sys.argv[1])))
