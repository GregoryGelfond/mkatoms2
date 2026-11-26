"""Tests of equivalent_mutants.py, on small Mull reports and lists."""

import sqlite3
from contextlib import closing
from pathlib import Path

import equivalent_mutants
import pytest

# The project that every report's files belong to.
PROJECT = Path("/project")

# Mull's status of a mutant that a test killed.
KILLED = 1

# The table of mutants in the SQLite report of Mull 0.39.1.
MUTANT_TABLE = """create table mutant (
    mutant_id text,
    mutator text,
    filename text,
    directory text,
    line_number int,
    column_number int,
    end_line_number int,
    end_column_number int,
    execution_status int,
    exit_status int,
    duration int,
    stdout text,
    stderr text,
    mutation_replacement text,
    run_identity text
)"""


def write_report(tmp_path: Path, mutants: list[tuple[str, int, int, str, int]]) -> Path:
    """Writes Mull's SQLite report of mutants, each as its file, line, column, mutator and
    status."""
    report = tmp_path / "mutants.sqlite"
    with closing(sqlite3.connect(report)) as database:
        database.execute(MUTANT_TABLE)
        database.executemany(
            "insert into mutant (filename, line_number, column_number, mutator, "
            "execution_status) values (?, ?, ?, ?, ?)",
            [
                (str(PROJECT / path), line, column, mutator, status)
                for path, line, column, mutator, status in mutants
            ],
        )
        database.commit()
    return report


def write_list(tmp_path: Path, text: str) -> Path:
    """Writes a list of equivalent mutants."""
    listing = tmp_path / "mutation-equivalents.txt"
    listing.write_text(text)
    return listing


def arguments(report: Path, listing: Path) -> list[str]:
    """Returns equivalent_mutants.py's arguments for a report and a list."""
    return [
        "--report",
        str(report),
        "--equivalents",
        str(listing),
        "--project",
        str(PROJECT),
    ]


def test_a_listed_survivor_passes(tmp_path: Path, capsys: pytest.CaptureFixture[str]) -> None:
    report = write_report(
        tmp_path,
        [("src/io.cpp", 3, 5, "cxx_remove_void_call", equivalent_mutants.SURVIVED)],
    )
    listing = write_list(
        tmp_path,
        "# Equivalent mutants.\nsrc/io.cpp:3:5: cxx_remove_void_call: a reason\n",
    )
    assert equivalent_mutants.main(arguments(report, listing)) == 0
    assert capsys.readouterr().out == ""


def test_an_unlisted_survivor_is_printed_and_fails(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    report = write_report(
        tmp_path, [("src/io.cpp", 3, 5, "cxx_eq_to_ne", equivalent_mutants.SURVIVED)]
    )
    listing = write_list(tmp_path, "")
    assert equivalent_mutants.main(arguments(report, listing)) == 1
    assert (
        capsys.readouterr().out
        == "src/io.cpp:3:5: cxx_eq_to_ne: survived, and is not listed as equivalent\n"
    )


def test_a_listed_mutant_that_was_killed_is_printed_and_fails(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    report = write_report(tmp_path, [("src/io.cpp", 3, 5, "cxx_eq_to_ne", KILLED)])
    listing = write_list(tmp_path, "src/io.cpp:3:5: cxx_eq_to_ne: a reason\n")
    assert equivalent_mutants.main(arguments(report, listing)) == 1
    assert (
        capsys.readouterr().out
        == "src/io.cpp:3:5: cxx_eq_to_ne: listed as equivalent, but killed\n"
    )


def test_a_listed_mutant_that_mull_did_not_make_is_printed_and_fails(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    report = write_report(tmp_path, [("src/io.cpp", 4, 5, "cxx_eq_to_ne", KILLED)])
    listing = write_list(tmp_path, "src/io.cpp:3:5: cxx_eq_to_ne: a reason\n")
    assert equivalent_mutants.main(arguments(report, listing)) == 1
    assert (
        capsys.readouterr().out
        == "src/io.cpp:3:5: cxx_eq_to_ne: listed as equivalent, but Mull made no such mutant\n"
    )


def test_a_mutant_that_one_program_kills_and_another_does_not_is_killed(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    report = write_report(
        tmp_path,
        [
            ("src/io.cpp", 3, 5, "cxx_eq_to_ne", equivalent_mutants.SURVIVED),
            ("src/io.cpp", 3, 5, "cxx_eq_to_ne", KILLED),
        ],
    )
    listing = write_list(tmp_path, "")
    assert equivalent_mutants.main(arguments(report, listing)) == 0
    assert capsys.readouterr().out == ""


def test_a_killed_mutant_that_is_not_listed_passes(tmp_path: Path) -> None:
    report = write_report(tmp_path, [("src/io.cpp", 3, 5, "cxx_eq_to_ne", KILLED)])
    listing = write_list(tmp_path, "")
    assert equivalent_mutants.main(arguments(report, listing)) == 0
