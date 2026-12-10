#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
engine="${UE_SOURCE_ROOT:-$HOME/.cache/skirmball-engine/5.8.1}"
project="$HOME/.cache/skirmball-build/server-project"
config="${1:-Development}"
id="${2:-local}"
case "$config" in Development|Shipping) ;; *) echo "Unsupported configuration" >&2; exit 2 ;; esac
[[ "$id" =~ ^[[:alnum:]][[:alnum:]_.-]{0,80}$ ]] || { echo "Invalid build identifier" >&2; exit 2; }
cook="$root/unreal/Saved/Cooked/LinuxServer"
test -d "$cook/Engine/Content"
test -d "$project/Binaries/Linux"
mkdir -p "$project/Saved/Cooked/LinuxServer"
rsync -a "$cook/" "$project/Saved/Cooked/LinuxServer/"

cd "$engine"
archive="$root/builds/server/linux-x64/$config/$id"
archive_args=()
container_args=(-nopak -noIoStore)
if [[ "$config" == Shipping ]]; then
    Engine/Build/BatchFiles/Linux/Build.sh UnrealPak Linux Development -MaxParallelActions=4
    container_args=(-pak -noIoStore)
    archive_args=(-archive "-archivedirectory=$archive")
fi
Engine/Build/BatchFiles/RunUAT.sh BuildCookRun "-project=$project/Skirmball.uproject" \
    -server -noclient -serverplatform=Linux "-serverconfig=$config" -skipbuild -skipcook \
    -stage "${container_args[@]}" -nop4 -unattended -utf8output "${archive_args[@]}"

if [[ "$config" == Development ]]; then
    # Keep Unreal staging on the native filesystem. An interrupted development mirror can resume file by file.
    staged="$project/Saved/StagedBuilds/LinuxServer"
    test -x "$staged/Skirmball/Binaries/Linux/SkirmballServer"
    if [[ "${SKIRMBALL_NATIVE_STAGE_ONLY:-0}" == 1 ]]; then
        echo "Staged development referee: $staged/Skirmball/Binaries/Linux/SkirmballServer"
        exit 0
    fi
    mkdir -p "$archive"
    rsync -rtp --delay-updates "$staged/" "$archive/"
    cmp "$staged/Skirmball/Binaries/Linux/SkirmballServer" "$archive/Skirmball/Binaries/Linux/SkirmballServer"
fi
