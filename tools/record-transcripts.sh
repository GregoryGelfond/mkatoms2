#!/bin/sh
# Records the transcript of every case that has a command.
set -eu
unset CDPATH

transcripts="$(dirname "$0")/../tests/transcripts"

set -- "$transcripts"/*/*/command
[ -f "$1" ] || {
    echo "$0: no case has a command under $transcripts" >&2
    exit 1
}

# The transcript being recorded, if any, which is removed at exit.
recording=
trap '[ -z "$recording" ] || rm -f "$recording"' EXIT
trap 'exit 1' HUP INT TERM

for command in "$@"; do
    case_dir=$(dirname "$command")
    recording=$case_dir/output.txt.new
    { sh -c 'cd "$1" && exec sh ./command 2> /dev/null' sh "$case_dir" || :; } > "$recording" ||
        exit
    [ -s "$recording" ] || {
        echo "${case_dir#"$transcripts"/}: the command printed nothing" >&2
        exit 1
    }
    mv -f "$recording" "$case_dir/output.txt"
    recording=
done
