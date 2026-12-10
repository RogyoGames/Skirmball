#!/usr/bin/env bash
set -euo pipefail

# Build against Ubuntu 26.04's libnode-dev (ABI 127); the production client does not load it.
source_dir="$(cd "$(dirname "$0")" && pwd)"
destination="${1:?Supply the dedicated server SkirmballGeometry directory}"
prefix="${2:-/usr}"
libdir="$prefix/lib/x86_64-linux-gnu"
test -f "$prefix/include/node/v8.h"
test -f "$libdir/libnode.so.127"
mkdir -p "$destination"

# With a private Ubuntu sysroot, stage its runtime dependencies beside the referee library.
# The same library uses the normal distribution search paths on an installed server.
files=(libSkirmballGeometry.so)
if [[ "$prefix" != /usr ]]; then
    for name in libnode.so.127 libada-url0.so.3 libllhttp.so.9.3 libsimdjson.so.29 libsimdutf.so.31; do
        install -m 644 "$libdir/$name" "$destination/$name"
        files+=("$name")
    done
    mkdir -p "$destination/licenses"
    for package in libnode127 libada-url0-3 libllhttp9.3 libsimdjson29 libsimdutf31; do
        license="$prefix/share/doc/$package/copyright"
        test -f "$license"
        install -m 644 "$license" "$destination/licenses/$package.txt"
        files+=("licenses/$package.txt")
    done
fi
g++ -std=c++20 -O3 -fPIC -fvisibility=hidden -shared -pthread -I"$prefix/include/node" \
    "$source_dir/GeometryProgram.cpp" -L"$libdir" -Wl,-rpath-link,"$libdir" \
    -Wl,--disable-new-dtags,-rpath,'$ORIGIN' -l:libnode.so.127 -o "$destination/libSkirmballGeometry.so"
printf '%s\n' "${files[@]}" > "$destination/runtime-files.txt.tmp"
mv -f -- "$destination/runtime-files.txt.tmp" "$destination/runtime-files.txt"
