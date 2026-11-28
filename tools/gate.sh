#!/bin/sh
# Runs every check, the cheap ones first and, on macOS arm64, the mutation run last, stops at the
# first that fails, and lists those that passed.
set -eu
unset CDPATH

cd "$(dirname "$0")/.."
members="format-check dup lint-py type-py test-py tidy test-clang test-gcc test-asan test-gcc-asan
plain-build readme-examples fuzz-seeds coverage crap warnings"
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
