#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
source_dir="$(cd "${1:?Pass the QuickJS-NG checkout used by the Challenger drawing worker}" && pwd)"
sdk="${UE_LINUX_SDK:-$HOME/.cache/skirmball-engine/5.8.1/Engine/Extras/ThirdPartyNotUE/SDKs/HostLinux/Linux_x64/v26_clang-20.1.8-rockylinux8/x86_64-unknown-linux-gnu}"
revision=6a9fe9af5ca0bf7c49ae697edef44864272317d1
[[ "$(git -c safe.directory="$source_dir" -C "$source_dir" rev-parse HEAD)" == "$revision" ]]
work="$(mktemp -d)"
trap 'rm -f -- "$work"/*.o "$work"/libqjs.a; rmdir -- "$work"' EXIT
for unit in cutils dtoa libregexp libunicode quickjs; do
    "$sdk/bin/clang" --target=x86_64-unknown-linux-gnu --sysroot="$sdk" -std=gnu11 -O3 -fPIC \
        -fvisibility=hidden -DNDEBUG -D_GNU_SOURCE -I"$source_dir" -c "$source_dir/$unit.c" -o "$work/$unit.o"
done
"$sdk/bin/llvm-ar" rcs "$work/libqjs.a" "$work"/*.o
install -D -m 644 "$work/libqjs.a" "$root/unreal/ThirdParty/QuickJS/Linux/libqjs.a"
