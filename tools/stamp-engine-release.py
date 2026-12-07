"""Apply the public release changelist to the matching private Unreal source checkout for local builds."""
import argparse
import json
from pathlib import Path
import subprocess

PIN = "71fe36aac5a8df5ccd66c763ffc902b29b6a9c43"
VERSION = (5,8,1,55116800)


def stamp(engine: Path, installed: Path) -> None:
    revision = subprocess.check_output(["git","-C",str(engine),"rev-parse","HEAD"],text=True).strip()
    if revision != PIN:
        raise ValueError(f"Unverified engine revision {revision}")
    source_file = engine / "Engine/Build/Build.version"
    source = json.loads(source_file.read_text())
    release = json.loads(installed.read_text(encoding="utf-8-sig"))
    keys = ("MajorVersion","MinorVersion","PatchVersion","CompatibleChangelist")
    if any(tuple(item[key] for key in keys) != VERSION for item in (source,release)):
        raise ValueError("Source and installed Windows engine are from different releases")
    if release["Changelist"] != 56057345 or source["Changelist"] not in (0,release["Changelist"]):
        raise ValueError("Unexpected release changelist")
    if source["Changelist"] == 0:
        source["Changelist"] = release["Changelist"]
        temporary = source_file.with_suffix(".version.tmp")
        temporary.write_bytes((json.dumps(source,indent="\t")+"\n").encode())
        temporary.replace(source_file)
    print(f"Engine source {revision}, build changelist {release['Changelist']}, compatible {VERSION[-1]}")


if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("engine",type=Path)
    parser.add_argument("installed_build_version",type=Path)
    args=parser.parse_args()
    stamp(args.engine,args.installed_build_version)
