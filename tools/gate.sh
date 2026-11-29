#!/bin/sh
# Runs every check, each a pixi task, the cheap ones first and, on macOS arm64, Mull's fetch first
# and the mutation run last, stops at the first that fails, and lists those that passed.
set -eu
unset CDPATH

cd "$(dirname "$0")/.."
members="format-check dup lint-py test-py tidy test-clang test-gcc test-asan test-gcc-asan
plain-build fuzz-seeds coverage crap warnings"
if [ "$(uname -s) $(uname -m)" = "Darwin arm64" ]; then
    members="fetch-mull $members mutate"
fi
passed=
for member in $members; do
    pixi run --skip-deps "$member" || {
        echo "$0: $member failed${passed:+, after $passed passed}" >&2
        exit 1
    }
    passed="${passed:+$passed, }$member"
done
echo "The gate ran, and each passed: $passed."
