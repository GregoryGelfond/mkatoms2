#!/bin/sh
# Builds the test programs with Mull's mutants of the library and the command, runs each once for
# each mutant, without the scaling tripwire and stopping at the first failing test, writes the
# mutants that no program kills to mutants.txt, and fails unless they are those that
# tests/mutation-equivalents.txt lists.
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
mull=$CONDA_PREFIX/opt/mull/bin
rm -f "$build/mutants.sqlite"
for program in mkatoms_tests mkatoms_allocation_tests; do
    "$mull/mull-runner" --no-cache --timeout 300000 --allow-surviving --no-output \
        --reporters SQLite --report-dir "$build" --report-name mutants \
        "$build/tests/$program" '~[scaling]' --abort
done
"$mull/mull-reporter" --reporters IDE --report-dir "$build" --report-name mutants \
    "$build/mutants.sqlite"
python tools/equivalent_mutants.py --report "$build/mutants.sqlite" \
    --equivalents tests/mutation-equivalents.txt --project "$source"
