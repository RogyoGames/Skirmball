"""Publish the Skirmball production centre with a finite CMT static inventory."""
from pathlib import Path
import json
from production.files import ROOT, atomic_write, write_json
from production.vestiaire import study_resources


def build(target=None):
    source = ROOT / "assets-bank/viewer/frontend"
    target = Path(target) if target else ROOT / "builds/viewer"
    names = ["index.html", *["scripts/" + path.name for path in sorted((source / "scripts").glob("*.js"))]]
    for folder in ('level', 'stadium', 'vestiaire'):
        names += [p.relative_to(source).as_posix() for p in sorted((source / folder).rglob('*')) if p.is_file()]
    for name in names:
        atomic_write(target / name, (source / name).read_bytes())
    # Publish the light cues, transitions and neon envelopes used by the stadium desk.
    reference = ROOT / "tools/unity/stadium-show/reference"
    show_modules = ("lighting-library.js", "lighting-mix.js", "lighting-transition.js", "neon-wave.js")
    resources = [reference / module for module in show_modules]
    resources.append(ROOT / "assets-bank/shared/stadium-lighting/shutout-lighting-score.json")
    for resource in resources:
        name = 'stadium/' + resource.name
        atomic_write(target / name, resource.read_bytes())
        names.append(name)
    for name, data in study_resources():
        atomic_write(target / name, data)
        names.append(name)
    styles = ["base", "workspace", "catalog", "media", "production", "navigation", "sprites", "wiki"]
    atomic_write(target / "app.css", "\n".join((source / "styles" / (name + ".css")).read_text(encoding="utf-8") for name in styles).encode())
    if not (target / "connection.json").exists():
        write_json(target / "connection.json", {"schema": 1, "endpoint": "", "token": ""})
    inventory = ["index.html", "app.css", "connection.json", *[name for name in names if name != "index.html"]]
    write_json(target / "preview-share.json", {"schema": 1, "files": inventory})
    return {"ok": True, "entry": str(target / "index.html"), "files": len(inventory)}


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--space-id", help="Prepare the same frontend in an owned test destination")
    args = parser.parse_args()
    target = None
    if args.space_id:
        import sys
        sys.path.insert(0, str(ROOT / "temporary-tool"))
        from temporary_spaces import TemporarySpaces
        target = TemporarySpaces().read(args.space_id, active_only=True)[0] / "builds/viewer"
    print(json.dumps(build(target)))
