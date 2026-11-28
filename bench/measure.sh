#!/bin/sh
# Runs the stage benchmarks of a build directory, then measures the time and peak memory of its
# mkatoms and of its mkatoms 2.20 on a generated transcript of each shape that both write alike.
set -eu

# Writes the usage and fails.
fail_with_usage() {
    echo "usage: sh bench/measure.sh BUILD-DIRECTORY" >&2
    exit 1
}

# Fails with the usage unless the one argument is a build directory holding the programs the script
# runs.
[ "$#" -eq 1 ] || fail_with_usage
build=$1
mkatoms=$build/mkatoms
original=$build/tests/mkatoms220/mkatoms220
stages_bench=$build/bench/stages_bench
generate_transcript=$build/bench/generate_transcript
for program in "$mkatoms" "$original" "$stages_bench" "$generate_transcript"; do
    [ -f "$program" ] && [ -x "$program" ] || fail_with_usage
done
transcripts=$build/bench/transcripts
mkdir -p "$transcripts"

# Prints the peak resident memory of a program that reads a transcript.
peak_memory() {
    if [ "$(uname)" = Darwin ]; then
        /usr/bin/time -l "$1" < "$2" 2>&1 > /dev/null | grep 'maximum resident set size'
    else
        /usr/bin/time -v "$1" < "$2" 2>&1 > /dev/null | grep 'Maximum resident set size'
    fi
}

# Runs the stage benchmarks, leaving out the lines that Google Benchmark writes where it cannot read
# the CPU's clock rate, as on macOS arm64; any other line shows.
stages=$transcripts/stages.txt
if ! "$stages_bench" > "$stages" 2>&1; then
    cat "$stages" >&2
    exit 1
fi
grep -v -x -F \
    -e 'Unable to determine clock rate from sysctl: hw.cpufrequency: No such file or directory' \
    -e 'This does not affect benchmark measurements, only the metadata output.' \
    -e '***WARNING*** Failed to set thread affinity. Estimated CPU frequency may be incorrect.' \
    "$stages" || [ $? -eq 1 ]
rm "$stages"

for measured in "many-small 1000000" "one-huge 1000000" "strings 100000" "optimisation 100000"; do
    set -- $measured
    transcript=$transcripts/$1-$2.txt
    "$generate_transcript" "$1" "$2" > "$transcript"
    echo "$1 $2: $(wc -c < "$transcript") bytes"
    "$mkatoms" < "$transcript" > "$transcripts/$1-mkatoms.out"
    "$original" < "$transcript" > "$transcripts/$1-2.20.out"
    if ! cmp -s "$transcripts/$1-mkatoms.out" "$transcripts/$1-2.20.out"; then
        echo "mkatoms and mkatoms 2.20 write different output for $1 $2" >&2
        exit 1
    fi
    rm "$transcripts/$1-mkatoms.out" "$transcripts/$1-2.20.out"
    hyperfine --shell=none --warmup 1 --min-runs 3 --input "$transcript" \
        --export-json "$transcripts/$1-$2.json" \
        --command-name "mkatoms $1" "$mkatoms" \
        --command-name "mkatoms 2.20 $1" "$original"
    echo "mkatoms: $(peak_memory "$mkatoms" "$transcript")"
    echo "mkatoms 2.20: $(peak_memory "$original" "$transcript")"
done
