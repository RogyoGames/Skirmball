#!/usr/bin/env bash
set -euo pipefail

project_root="$(cd "$(dirname "$0")/.." && pwd)"
engine_root="${UE_SOURCE_ROOT:-$HOME/.cache/skirmball-engine/5.8.1}"
stage="$HOME/.cache/skirmball-build/server-project"
config="${1:-Development}"
case "$config" in Development|Shipping) ;; *) echo "Unsupported configuration" >&2; exit 2 ;; esac
test -x "$engine_root/Engine/Build/BatchFiles/Linux/Build.sh"
installed="${UE_INSTALLED_BUILD_VERSION:-/mnt/c/Program Files/Epic Games/UE_5.8/Engine/Build/Build.version}"
python3 -B "$project_root/tools/stamp-engine-release.py" "$engine_root" "$installed"
mkdir -p "$stage/Source" "$stage/Config"
# Changed inputs must be newer than their Linux objects even if an earlier engine build took an hour.
rsync -rc "$project_root/unreal/Source/" "$stage/Source/"
rsync -rc "$project_root/unreal/Config/" "$stage/Config/"
cp "$project_root/unreal/Skirmball.uproject" "$stage/"
cd "$engine_root"
Engine/Build/BatchFiles/BuildUBT.sh
Engine/Build/BatchFiles/Linux/Build.sh SkirmballServer Linux "$config" "-Project=$stage/Skirmball.uproject" -NoDebugInfo -MaxParallelActions=4 -NoUBTMakefiles
out="$project_root/builds/server/linux-x64/$config/native"
mkdir -p "$out"
rsync -a "$stage/Binaries/Linux/" "$out/"
echo "Linux server binaries: $out. Cooking and staging require separate validation."
