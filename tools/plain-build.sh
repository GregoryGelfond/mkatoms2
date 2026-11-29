#!/bin/sh
# Builds and installs mkatoms with CMake alone, in a cleared environment with the system compiler,
# fails if any line of CMake's, the compiler's or the linker's output warns, checks that it
# installed the Release configuration, then checks the installed mkatoms against every recorded
# case.
set -eu
unset CDPATH

source=$(cd "$(dirname "$0")/.." && pwd)
cmake=$(command -v cmake)
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT

# Runs a command with no environment but a home directory and the system's search path.
plainly() {
    env -i HOME="$HOME" PATH=/usr/bin:/bin "$@"
}

# Configures, builds and installs mkatoms in the scratch directory.
build_and_install() {
    (cd "$source" && plainly "$cmake" -B "$scratch/build") &&
        plainly "$cmake" --build "$scratch/build" --parallel 8 &&
        plainly "$cmake" --install "$scratch/build" --prefix "$scratch/prefix"
}

if ! build_and_install > "$scratch/build.log" 2>&1; then
    cat "$scratch/build.log" >&2
    exit 1
fi
cat "$scratch/build.log"
if grep -i warning "$scratch/build.log" >&2; then
    echo "the plain build's output warns" >&2
    exit 1
fi
if ! grep -q -x -- '-- Install configuration: "Release"' "$scratch/build.log"; then
    echo "the plain build installed a configuration other than Release" >&2
    exit 1
fi
if [ -e "$scratch/build/_deps" ]; then
    echo "the plain configure fetched dependencies" >&2
    exit 1
fi
sh "$source/tools/check-recorded-cases.sh" "$scratch/prefix/bin/mkatoms"
