#!/bin/sh
# Builds the suite with Mull's mutants of the library and the command, runs it once for each mutant,
# without the scaling tripwire and stopping at the first failing test, and fails unless the mutants
# that survive are those that tests/mutation-equivalents.txt lists.
set -eu
unset CDPATH

source=$(cd "$(dirname "$0")/.." && pwd)
build=$source/build/clang-libcxx-mutation
cd "$source"
# The configuration that Mull's compiler plugin and runner read.
MULL_CONFIG=$source/mull.yml
export MULL_CONFIG
cmake --preset clang-libcxx-mutation
cmake --build --preset clang-libcxx-mutation
rm -f "$build/mutants.sqlite"
"$CONDA_PREFIX/opt/mull/bin/mull-runner" --no-cache --timeout 300000 --allow-surviving \
    --no-output --reporters IDE --reporters SQLite --report-dir "$build" --report-name mutants \
    "$build/tests/mkatoms_tests" '~[scaling]' --abort
python tools/equivalent_mutants.py --report "$build/mutants.sqlite" \
    --equivalents tests/mutation-equivalents.txt --project "$source"
