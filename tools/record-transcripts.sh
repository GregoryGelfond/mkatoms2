#!/bin/sh
# Records the transcript of every case that has a command.
set -eu

transcripts="$(dirname "$0")/../tests/transcripts"

for case_dir in "$transcripts"/*/*; do
    [ -f "$case_dir/command" ] || continue
    (
        cd "$case_dir"
        { sh ./command 2> /dev/null || :; } > output.txt
    )
done
