#!/bin/sh
# Configures every configure preset that this machine offers, each in an empty build directory,
# builds every target of its default build, and fails if any line of CMake's, the compiler's or the
# linker's output warns, or if a build fails.
set -eu
unset CDPATH

source=$(cd "$(dirname "$0")/.." && pwd)
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT
cd "$source"
# The configuration that Mull's compiler plugin reads, from any build directory.
MULL_CONFIG=$source/mull.yml
export MULL_CONFIG
presets=$(cmake --list-presets=configure | sed -n 's/^  "\([^"]*\)".*/\1/p')
[ -n "$presets" ] || { echo "$0: no configure preset is offered here" >&2; exit 1; }
failed=
for preset in $presets; do
    log=$scratch/$preset.log
    if ! { cmake --preset "$preset" -B "$scratch/$preset" -DMKATOMS_LINK_COMPILATION_DATABASE=OFF &&
        cmake --build "$scratch/$preset" --parallel 8 -- -k 0; } > "$log" 2>&1; then
        cat "$log" >&2
        echo "$preset: the build failed" >&2
        failed=1
    elif grep -i warning "$log" >&2; then
        echo "$preset: the output warns" >&2
        failed=1
    else
        echo "$preset: no warning"
    fi
    rm -rf "${scratch:?}/$preset"
done
[ -z "$failed" ]
