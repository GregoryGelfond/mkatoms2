#!/bin/sh
# Runs clang-format with the arguments given over every C++ file that git tracks or would track,
# and fails if git fails or lists none.
set -eu
unset CDPATH

cd "$(dirname "$0")/.."
files=$(mktemp)
trap 'rm -f "$files"' EXIT
git ls-files -z --cached --others --exclude-standard -- '*.cpp' '*.hpp' > "$files"
[ -s "$files" ] || { echo "$0: git lists no C++ file" >&2; exit 1; }
xargs -0 clang-format "$@" < "$files"
