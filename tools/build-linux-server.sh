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
mkdir -p "$stage/ThirdParty/QuickJS" "$stage/Content/StadiumRules"
rsync -rc --exclude=Win64 "$project_root/unreal/ThirdParty/QuickJS/" "$stage/ThirdParty/QuickJS/"
rsync -rc "$project_root/unreal/Content/StadiumRules/" "$stage/Content/StadiumRules/"
cp "$project_root/unreal/Skirmball.uproject" "$stage/"
geometry="$stage/ThirdParty/RefereeGeometry/Linux"
case "${SKIRMBALL_SERVER_GEOMETRY:-quickjs}" in
    quickjs)
        # This generated receipt alone selects the private Ubuntu variant for UBT.
        rm -f -- "$geometry/runtime-files.txt"
        ;;
    v8)
        bash "$project_root/tools/pose-runtime-linux/build.sh" "$geometry" "${SKIRMBALL_V8_PREFIX:-/usr}"
        ;;
    *) echo "Unsupported SKIRMBALL_SERVER_GEOMETRY; use quickjs or v8." >&2; exit 2 ;;
esac
cd "$engine_root"
Engine/Build/BatchFiles/BuildUBT.sh
link_args=()
if [[ "${SKIRMBALL_COMPACT_LINK:-0}" == 1 ]]; then
    [[ "$config" == Development ]] || { echo "Compact linking is for local Development builds." >&2; exit 2; }
    # Avoid linking the engine's full DWARF into the temporary ELF on a space-constrained WSL host.
    # UBT still produces the executable and its function-name crash symbol map.
    link_args+=("-NoUBA" "-LinkerArguments=-Wl,--threads=1,--strip-debug")
fi
# With symbol extraction disabled UBT creates a text sentinel. Some incremental builds append
# to that sentinel. Keep a single record, preserving actual ELF debug companions.
normalize_debug_marker() {
    local marker="$stage/Binaries/Linux/SkirmballServer.debug"
    if [[ -f "$marker" && ! -L "$marker" ]] && cmp -s -n 11 "$marker" <(printf 'DummyDebug\n') &&
       [[ "$(tail -c 11 -- "$marker")" == DummyDebug ]]; then
        truncate --size=11 -- "$marker"
    fi
}
normalize_debug_marker
Engine/Build/BatchFiles/Linux/Build.sh SkirmballServer Linux "$config" "-Project=$stage/Skirmball.uproject" -NoDebugInfo -MaxParallelActions=4 -NoUBTMakefiles "${link_args[@]}"
normalize_debug_marker
out="$project_root/builds/server/linux-x64/$config/native"
mkdir -p "$out"
# UBT owns any debug companion alongside the binary on the Linux filesystem.
# The Windows-side runtime mirror only needs the executable, target receipt and crash symbol map.
rsync -a --exclude='*.debug' "$stage/Binaries/Linux/" "$out/"
echo "Linux server binaries: $out. Cooking and staging require separate validation."
