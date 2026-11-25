#!/bin/sh
# Builds and installs mkatoms with CMake alone, in a cleared environment with the system compiler,
# then checks the installed mkatoms against every recorded case.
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

(cd "$source" && plainly "$cmake" -B "$scratch/build")
plainly "$cmake" --build "$scratch/build" --parallel 8
plainly "$cmake" --install "$scratch/build" --prefix "$scratch/prefix"
if [ -e "$scratch/build/_deps" ]; then
    echo "the plain configure fetched dependencies" >&2
    exit 1
fi
sh "$source/tools/check-recorded-cases.sh" "$scratch/prefix/bin/mkatoms"
