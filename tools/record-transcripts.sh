#!/bin/sh
# Records the transcript of every case that has a command.
set -eu
unset CDPATH

transcripts="$(dirname "$0")/../tests/transcripts"

for case_dir in "$transcripts"/*/*; do
    [ -f "$case_dir/command" ] || continue
    (
        cd "$case_dir"
        trap 'rm -f output.txt.new' EXIT
        trap 'exit 1' HUP INT TERM
        { sh ./command 2> /dev/null || :; } > output.txt.new || exit
        [ -s output.txt.new ] || {
            echo "${case_dir#"$transcripts"/}: the command printed nothing" >&2
            exit 1
        }
        mv -f output.txt.new output.txt
    )
done
