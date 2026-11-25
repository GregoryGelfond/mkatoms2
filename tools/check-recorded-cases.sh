#!/bin/sh
# Runs an mkatoms on every recorded case under each selection, and fails unless it writes the
# expected output and exits as the case's status calls for, naming the refused line of a refusal.
set -eu
unset CDPATH

if [ "$#" -ne 1 ]; then
    echo "usage: sh tools/check-recorded-cases.sh MKATOMS" >&2
    exit 1
fi
mkatoms=$1
transcripts="$(dirname "$0")/../tests/transcripts"
if [ ! -d "$transcripts" ]; then
    echo "$0: no recorded cases under $transcripts" >&2
    exit 1
fi
written=$(mktemp -d)
trap 'rm -rf "$written"' EXIT

# Prints the exit status that a status, as a status file spells it, calls for.
exit_status_for() {
    case $1 in
    conclusive) echo 0 ;;
    no_conclusion | unknown | truncated | cut_short | optimality_unproven) echo 1 ;;
    "refused "*) echo 3 ;;
    *)
        echo "no exit status is known for the status $1" >&2
        exit 1
        ;;
    esac
}

# Runs mkatoms on a case under a selection, optimal or all, and prints each way that what it writes
# and its exit status differ from what the case expects.
differences() {
    case_dir=$1
    selection=$2
    recorded_case=${case_dir#"$transcripts"/}
    solver=${recorded_case%%/*}
    if [ "$selection" = all ]; then
        set -- -x
        expected_output=expected-all.txt
        status_file=expected-status-all
    else
        set --
        expected_output=expected-optimal.txt
        status_file=expected-status
    fi
    [ "$solver" = synthetic ] || set -- "$@" "--solver=$solver"
    exit_status=0
    "$mkatoms" "$@" < "$case_dir/output.txt" > "$written/output" 2> "$written/diagnostics" ||
        exit_status=$?
    status=$(head -n 1 "$case_dir/$status_file")
    expected_exit_status=$(exit_status_for "$status")
    cmp -s "$written/output" "$case_dir/$expected_output" ||
        echo "$recorded_case, $selection: the output differs"
    [ "$exit_status" -eq "$expected_exit_status" ] ||
        echo "$recorded_case, $selection: exit status $exit_status, not $expected_exit_status"
    case $status in
    "refused "*)
        line=${status##* }
        case $(head -n 1 "$written/diagnostics") in
        "mkatoms: line $line: "*) ;;
        *) echo "$recorded_case, $selection: the refusal is not at line $line" ;;
        esac
        ;;
    esac
}

runs=0
for case_dir in "$transcripts"/*/*; do
    for selection in optimal all; do
        differences "$case_dir" "$selection" >> "$written/differences"
        runs=$((runs + 1))
    done
done
if [ -s "$written/differences" ]; then
    cat "$written/differences" >&2
    exit 1
fi
echo "$runs runs as expected"
