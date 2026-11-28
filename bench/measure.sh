#!/bin/sh
# Runs the stage benchmarks of a build directory, then measures the time, the throughput and the
# peak memory of its mkatoms and of its mkatoms 2.20 on a generated transcript of each shape that
# both write alike.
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

# Prints the peak resident memory, in bytes, of a program that reads a transcript; fails if the
# system's time prints none.
peak_memory() {
    if [ "$(uname)" = Darwin ]; then
        /usr/bin/time -l "$1" < "$2" 2>&1 > /dev/null |
            awk '/maximum resident set size/ { print $1; found = 1 } END { exit !found }'
    else
        /usr/bin/time -v "$1" < "$2" 2>&1 > /dev/null |
            awk '/Maximum resident set size/ { print $NF * 1024; found = 1 } END { exit !found }'
    fi
}

# Prints the throughput in MB/s of the command that hyperfine's export of its timings names, on a
# transcript of a size in bytes: the size over 10^6 times the command's mean wall-clock time. Fails,
# with a diagnostic, on an export that gives no positive mean time in seconds for the command.
throughput() {
    python3 -c '
import json, sys
timings, name, size = sys.argv[1], sys.argv[2], int(sys.argv[3])
try:
    results = json.load(open(timings))["results"]
    seconds = next(each["summary"]["time_wall_clock"] for each in results if each["name"] == name)
    mean = seconds["mean"] if seconds["unit"] == "second" else 0
except (KeyError, TypeError, StopIteration, ValueError):
    mean = 0
if not isinstance(mean, (int, float)) or mean <= 0:
    sys.exit(f"hyperfine\x27s export gives no positive mean time in seconds for {name}")
print(f"{size / (1e6 * mean):.1f}")
' "$1" "$2" "$3"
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
    size=$(wc -c < "$transcript" | tr -d ' ')
    echo "$1 $2: $size bytes"
    "$mkatoms" < "$transcript" > "$transcripts/$1-mkatoms.out"
    "$original" < "$transcript" > "$transcripts/$1-2.20.out"
    if ! cmp -s "$transcripts/$1-mkatoms.out" "$transcripts/$1-2.20.out"; then
        echo "mkatoms and mkatoms 2.20 write different output for $1 $2" >&2
        exit 1
    fi
    rm "$transcripts/$1-mkatoms.out" "$transcripts/$1-2.20.out"
    timings=$transcripts/$1-$2.json
    hyperfine --shell=none --warmup 1 --min-runs 3 --input "$transcript" --export-json "$timings" \
        --command-name "mkatoms $1" "$mkatoms" \
        --command-name "mkatoms 2.20 $1" "$original"
    mkatoms_throughput=$(throughput "$timings" "mkatoms $1" "$size")
    original_throughput=$(throughput "$timings" "mkatoms 2.20 $1" "$size")
    mkatoms_peak=$(peak_memory "$mkatoms" "$transcript")
    original_peak=$(peak_memory "$original" "$transcript")
    echo "mkatoms: $mkatoms_throughput MB/s, $mkatoms_peak bytes of peak resident memory"
    echo "mkatoms 2.20: $original_throughput MB/s, $original_peak bytes of peak resident memory"
done
