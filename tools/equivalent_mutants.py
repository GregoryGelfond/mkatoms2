"""Fails unless the mutants that survive in Mull's SQLite report are the equivalent mutants that a
list names, and prints each survivor that it does not name and each one it names that was killed or
that Mull did not make."""

import argparse
import sqlite3
import sys
from collections.abc import Sequence
from contextlib import closing
from pathlib import Path
from typing import NamedTuple

# Mull's status of a mutant under which every test passed.
SURVIVED = 2


class Mutant(NamedTuple):
    """A mutant: its file, relative to the project, its line and column, and its mutator."""

    path: str
    line: int
    column: int
    mutator: str

    def __str__(self) -> str:
        return f"{self.path}:{self.line}:{self.column}: {self.mutator}"


class MutationRun(NamedTuple):
    """The mutants of a mutation run: those that Mull made, and those of them that no test program
    killed."""

    made: set[Mutant]
    survivors: set[Mutant]


def mutation_run_in(report: Path, project: Path) -> MutationRun:
    """Returns the mutation run that Mull's SQLite report records, over each test program."""
    with closing(sqlite3.connect(report)) as database:
        rows = database.execute(
            "select filename, line_number, column_number, mutator, execution_status from mutant"
        ).fetchall()
    statuses = [
        (
            Mutant(str(Path(filename).relative_to(project)), line, column, mutator),
            status,
        )
        for filename, line, column, mutator, status in rows
    ]
    killed = {mutant for mutant, status in statuses if status != SURVIVED}
    return MutationRun(
        made={mutant for mutant, _status in statuses},
        survivors={mutant for mutant, status in statuses if status == SURVIVED} - killed,
    )


def mutant_named(entry: str) -> Mutant:
    """Returns the mutant that an entry of the list names, as path:line:column: mutator: reason."""
    path, line, column, mutator, _reason = (part.strip() for part in entry.split(":", 4))
    return Mutant(path, int(line), int(column), mutator)


def equivalents_in(listing: Path) -> set[Mutant]:
    """Returns the mutants that a list names, one to a line, skipping blank lines and comments."""
    return {
        mutant_named(line)
        for line in listing.read_text().splitlines()
        if line.strip() and not line.startswith("#")
    }


def main(arguments: Sequence[str]) -> int:
    """Prints each survivor the list does not name, and each named mutant that was killed or that
    Mull did not make."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", type=Path, required=True, help="Mull's SQLite report")
    parser.add_argument(
        "--equivalents", type=Path, required=True, help="the list of equivalent mutants"
    )
    parser.add_argument(
        "--project",
        type=Path,
        required=True,
        help="the directory the list's paths start from",
    )
    options = parser.parse_args(arguments)
    run = mutation_run_in(options.report, options.project.resolve())
    equivalents = equivalents_in(options.equivalents)
    for mutant in sorted(run.survivors - equivalents):
        print(f"{mutant}: survived, and is not listed as equivalent")
    for mutant in sorted((equivalents - run.survivors) & run.made):
        print(f"{mutant}: listed as equivalent, but killed")
    for mutant in sorted(equivalents - run.made):
        print(f"{mutant}: listed as equivalent, but Mull made no such mutant")
    return 1 if run.survivors != equivalents else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
