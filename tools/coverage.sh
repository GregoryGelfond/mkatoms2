#!/bin/sh
# Builds mkatoms for coverage, runs the suite with each program it runs writing its profile, and
# writes llvm-cov's report of the code in src, include, app, bench and fuzz that those programs
# hold: the two test programs, mkatoms, the transcript generator and the stage benchmarks.
set -eu
unset CDPATH

source=$(cd "$(dirname "$0")/.." && pwd)
build=$source/build/clang-libcxx-coverage
cd "$source"
cmake --preset clang-libcxx-coverage
cmake --build --preset clang-libcxx-coverage
mkdir -p "$build/profiles"
find "$build/profiles" -name '*.profraw' -exec rm -f {} +
ctest --preset clang-libcxx-coverage
llvm-profdata merge -sparse "$build"/profiles/*.profraw -o "$build/coverage.profdata"
llvm-cov export -format=text -instr-profile="$build/coverage.profdata" \
    "$build/tests/mkatoms_tests" -object "$build/tests/mkatoms_allocation_tests" \
    -object "$build/mkatoms" \
    -object "$build/bench/generate_transcript" -object "$build/bench/stages_bench" \
    src include app bench fuzz > "$build/coverage.json"
