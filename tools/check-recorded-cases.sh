#!/bin/sh
# Runs an mkatoms on every recorded case under each selection, and fails unless it writes the
# expected output, and exits and begins its diagnostic as the case's status calls for.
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
# The carriage return of a line that \r\n ends.
carriage_return=$(printf '\r')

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

# Prints the description of a refusal's kind, as a status file spells the kind.
description_of() {
    case $1 in
    unrecognised_input) echo "not the output of a supported solver" ;;
    contradicting_banner) echo "another solver's banner contradicts the named solver" ;;
    unrecognised_line) echo "unrecognised line" ;;
    malformed_entry) echo "malformed entry" ;;
    malformed_assignment) echo "malformed assignment" ;;
    malformed_cost) echo "malformed cost" ;;
    cost_out_of_range) echo "cost out of range" ;;
    cost_shape_changed) echo "cost with different priorities from earlier costs" ;;
    cost_worsened) echo "cost worse than the best so far" ;;
    better_after_settled) echo "better cost after settled answer sets were written" ;;
    unsupported_mode) echo "unsupported solver mode" ;;
    ShownTermAsFact) echo "shown term cannot be written as a fact" ;;
    *)
        echo "no description is known for the refusal kind $1" >&2
        exit 1
        ;;
    esac
}

# Prints the diagnostic that a run's status, other than a refusal, calls for, given the case's
# directory; nothing for a conclusive run.
diagnostic_for() {
    case $1 in
    conclusive) ;;
    no_conclusion)
        # A non-blank line is neither empty nor only the carriage return of a \r\n ending.
        if grep -q -v -x -e '' -e "$carriage_return" "$2/output.txt"; then
            echo "mkatoms: the solver reached no conclusion"
        else
            echo "mkatoms: no solver output"
        fi
        ;;
    unknown) echo "mkatoms: the solver's result is unknown" ;;
    truncated) echo "mkatoms: the input ended inside an answer set" ;;
    cut_short) echo "mkatoms: the search was cut short" ;;
    optimality_unproven) echo "mkatoms: optimality was not proven" ;;
    *)
        echo "no diagnostic is known for the status $1" >&2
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
    diagnostic=$(head -n 1 "$written/diagnostics")
    case $status in
    "refused "*)
        line=${status##* }
        kind=${status#refused }
        kind=${kind% *}
        description=$(description_of "$kind")
        case $diagnostic in
        "mkatoms: line $line: "*) ;;
        *) echo "$recorded_case, $selection: the refusal is not at line $line" ;;
        esac
        case ${diagnostic#mkatoms: line *: } in
        "$description" | "$description: "*) ;;
        *) echo "$recorded_case, $selection: the refusal is not $kind" ;;
        esac
        ;;
    *)
        [ "$diagnostic" = "$(diagnostic_for "$status" "$case_dir")" ] ||
            echo "$recorded_case, $selection: the diagnostic is not the one that $status calls for"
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
