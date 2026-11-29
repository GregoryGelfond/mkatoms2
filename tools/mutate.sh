#!/bin/sh
# Builds the test programs with Mull's mutants of the library and the command, runs mkatoms_tests
# once for each mutant and mkatoms_allocation_tests once for each mutant of src/io.cpp and app, each
# without the scaling tripwire and the tools' tests and stopping at the first failing test, writes
# Mull's messages without its progress bars and the mutants that no program kills to mutants.txt,
# and fails unless those mutants are the ones that tests/mutation-equivalents.txt lists.
set -eu
unset CDPATH

source=$(cd "$(dirname "$0")/.." && pwd)
build=$source/build/clang-libcxx-mutation
cd "$source"
# The configuration that Mull's compiler plugin reads.
MULL_CONFIG=$source/mull.yml
export MULL_CONFIG
cmake --preset clang-libcxx-mutation
cmake --build --preset clang-libcxx-mutation
mull=$CONDA_PREFIX/opt/mull/bin

# Runs Mull's runner on a test program with a configuration, which selects the mutants it runs,
# writes what it writes without its progress bars, and fails as the runner fails. --timeout bounds
# the program's runs without a mutant, and Mull bounds each mutant's run at ten times the last of
# those.
run_mull() {
    {
        status=0
        MULL_CONFIG=$2 "$mull/mull-runner" --no-cache --timeout 300000 --allow-surviving \
            --no-output --reporters SQLite --report-dir "$build" --report-name mutants \
            "$build/tests/$1" '~[scaling]~[tool]' --abort 2>&1 || status=$?
        echo "$status" > "$build/mull-runner.status"
    } | sed -u '/^ *\[[#-]*\] [0-9]*\/[0-9]*\. /d'
    return "$(cat "$build/mull-runner.status")"
}

rm -f "$build/mutants.sqlite"
run_mull mkatoms_tests "$source/mull.yml"
run_mull mkatoms_allocation_tests "$source/mull-allocation-tests.yml"
"$mull/mull-reporter" --allow-surviving --reporters IDE --report-dir "$build" \
    --report-name mutants "$build/mutants.sqlite"
# The survivors that Mull's report lists and the listed equivalent mutants, each as
# file:line:column: mutator; the run fails unless they are the same.
sed -n -e "s|^$source/||" -e 's/: warning: Survived: .* \[\([a-z_]*\)\]$/: \1/p' \
    "$build/mutants.txt" | sort > "$build/survivors.txt"
grep '^[^#]' tests/mutation-equivalents.txt | cut -d : -f 1-4 | sort > "$build/equivalents.txt"
diff -u "$build/equivalents.txt" "$build/survivors.txt"
