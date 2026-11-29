#!/bin/sh
# Builds the test programs with Mull's mutants of the library and the command, runs mkatoms_tests
# once for each mutant and mkatoms_allocation_tests once for each mutant of src/io.cpp and app, each
# without the scaling tripwire and the tools' tests and stopping at the first failing test, writes
# Mull's messages without its progress bars and its report of the mutants that survive the runs to
# mutants.txt, and fails unless those mutants are the ones that tests/mutation-equivalents.txt
# lists.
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
    } | sed -u '/^ *\[[#-]*\] [0-9]*\/[0-9]*\. \(Finished in \)\{0,1\}[0-9][0-9.hms]*$/d'
    return "$(cat "$build/mull-runner.status")"
}

rm -f "$build/mutants.sqlite"
run_mull mkatoms_tests "$source/mull.yml"
run_mull mkatoms_allocation_tests "$source/mull-allocation-tests.yml"
"$mull/mull-reporter" --allow-surviving --reporters IDE --report-dir "$build" \
    --report-name mutants "$build/mutants.sqlite"
# Fails, naming each, on a mutant whose runs replace its code in more than one way.
ambiguous_mutants=$(/usr/bin/sqlite3 "$build/mutants.sqlite" "select mutant_id ||
    ': more than one replacement across the runs' from mutant group by mutant_id
    having count(distinct mutation_replacement) > 1")
if [ -n "$ambiguous_mutants" ]; then
    echo "$ambiguous_mutants" >&2
    exit 1
fi
# Mull's status of a mutant's run in which every test passed.
passed=2
# The survivors, the mutants every run of which passed, and the listed equivalent mutants, each as
# file:line:column: mutator.
/usr/bin/sqlite3 "$build/mutants.sqlite" "select substr(filename, ${#source} + 2) || ':' ||
    line_number || ':' || column_number || ': ' || mutator from mutant group by mutant_id
    having min(execution_status = $passed)" | sort > "$build/survivors.txt"
grep '^[^#]' tests/mutation-equivalents.txt | cut -d : -f 1-4 | sort > "$build/equivalents.txt"
# Fails unless Mull's report counts as many survivors, none where it lists none, and lists no
# mutant as not covered, and then unless the survivors are the listed equivalent mutants.
reported_count=$(sed -n 's/^\[info\] Survived mutants (\([0-9]*\)\/[0-9]*):$/\1/p' \
    "$build/mutants.txt")
survivor_count=$(($(wc -l < "$build/survivors.txt")))
if [ "$survivor_count" -ne "${reported_count:-0}" ]; then
    echo "$0: $survivor_count mutants survive, and Mull's report counts ${reported_count:-0}" >&2
    exit 1
fi
if grep '^\[info\] Not Covered mutants' "$build/mutants.txt" >&2; then
    echo "$0: Mull's report lists mutants as not covered" >&2
    exit 1
fi
diff -u "$build/equivalents.txt" "$build/survivors.txt"
