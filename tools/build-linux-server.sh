#!/usr/bin/env bash
set -euo pipefail

project_root="$(cd "$(dirname "$0")/.." && pwd)"
engine_root="${UE_SOURCE_ROOT:-$HOME/.cache/skirmball-engine/5.8.1}"
stage="$HOME/.cache/skirmball-build/server-project"
config="${1:-Development}"
case "$config" in Development|Shipping) ;; *) echo "Unsupported configuration" >&2; exit 2 ;; esac
test -x "$engine_root/Engine/Build/BatchFiles/Linux/Build.sh"
mkdir -p "$stage/Source" "$stage/Config"
rsync -a "$project_root/unreal/Source/" "$stage/Source/"
rsync -a "$project_root/unreal/Config/" "$stage/Config/"
cp "$project_root/unreal/Skirmball.uproject" "$stage/"
cd "$engine_root"
Engine/Build/BatchFiles/BuildUBT.sh
Engine/Build/BatchFiles/Linux/Build.sh SkirmballServer Linux "$config" "-Project=$stage/Skirmball.uproject" -NoDebugInfo -MaxParallelActions=4 -NoUBTMakefiles
out="$project_root/builds/server/linux-x64/$config/native"
mkdir -p "$out"
rsync -a "$stage/Binaries/Linux/" "$out/"
echo "Linux server binaries: $out. Cooking and staging require separate validation."
