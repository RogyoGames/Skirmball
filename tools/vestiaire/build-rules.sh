#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
compiler="${WASI_CXX:-$HOME/.cache/skirmball-tools/wasi-sdk-25.0-x86_64-linux/bin/clang++}"
if [[ ! -x "$compiler" ]]; then
    echo 'Set WASI_CXX to the clang++ executable in WASI SDK 25.' >&2
    exit 1
fi
match=unreal/Source/Skirmball/Private/Match
out=builds/vestiaire-rules
mkdir -p "$out"
tmp=$(mktemp -d)
output=$(mktemp "$out/match-XXXXXXXX.writing")
trap 'rm -rf "$tmp"; rm -f "$output"' EXIT
# An isolated source copy also avoids repeated cross-filesystem include lookups in WSL.
cp -R "$match" "$tmp/rules"
cp tools/vestiaire/LockerPlans.inl "$tmp/rules/"
cp tools/vestiaire/bridge.cpp "$tmp/"
sources=(LockerRoom ChallengerPose ChallengerMovement ArenaGeometry SportCourt StadiumFleet FleetDrive FleetCombat PersonalCapacity DefensiveField WeaponDefinition MatchRandom ChallengerTargeting MatchPreparation SportMatch MatchScoreboard BallPossession TeamTactics SportEmitters MatchBoundaries RescueNavigation AmbulanceMission FleetCleaning)
files=()
for name in "${sources[@]}"; do files+=("$tmp/rules/$name.cpp"); done
"$compiler" -std=c++17 -O2 -ffp-contract=off -fno-exceptions -mexec-model=reactor -I"$tmp/rules" -Wl,--strip-all "$tmp/bridge.cpp" "${files[@]}" -o "$tmp/match.wasm"
cp "$tmp/match.wasm" "$output"
mv -f "$output" "$out/match.wasm"
