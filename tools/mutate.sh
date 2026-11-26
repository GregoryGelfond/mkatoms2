#!/bin/sh
# Builds the test programs with Mull's mutants of the library and the command, runs each once for
# each mutant, without the scaling tripwire and stopping at the first failing test, writes Mull's
# messages without its progress bars and the mutants that no program kills to mutants.txt, and fails
# unless those mutants are the ones that tests/mutation-equivalents.txt lists.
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

# Runs Mull's runner with the arguments given, writes what it writes without its progress bars, and
# fails as the runner fails.
run_mull() {
    {
        status=0
        "$mull/mull-runner" "$@" 2>&1 || status=$?
        echo "$status" > "$build/mull-runner.status"
    } | python tools/without_progress_bars.py
    return "$(cat "$build/mull-runner.status")"
}

rm -f "$build/mutants.sqlite"
for program in mkatoms_tests mkatoms_allocation_tests; do
    run_mull --no-cache --timeout 300000 --allow-surviving --no-output --reporters SQLite \
        --report-dir "$build" --report-name mutants "$build/tests/$program" '~[scaling]' --abort
done
"$mull/mull-reporter" --allow-surviving --reporters IDE --report-dir "$build" \
    --report-name mutants "$build/mutants.sqlite"
python tools/equivalent_mutants.py --report "$build/mutants.sqlite" \
    --equivalents tests/mutation-equivalents.txt --project "$source"
