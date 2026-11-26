"""Tests of coverage_floor.py, on small llvm-cov reports."""

import json
from pathlib import Path

import coverage_floor
import pytest

# The project that every report's files belong to.
PROJECT = Path("/project")


def summary(lines: float, branches: float, branch_count: int = 10) -> dict[str, object]:
    """Returns llvm-cov's summary of line and branch coverage, in percent, over a count of
    branches."""
    return {
        "lines": {"percent": lines},
        "branches": {"count": branch_count, "percent": branches},
    }


def write_report(
    tmp_path: Path, files: dict[str, dict[str, object]], totals: dict[str, object]
) -> Path:
    """Writes llvm-cov's export of the summaries of files of the project, and of their totals."""
    report = tmp_path / "coverage.json"
    exported = [
        {"filename": str(PROJECT / path), "summary": file_summary}
        for path, file_summary in files.items()
    ]
    report.write_text(json.dumps({"data": [{"files": exported, "totals": totals}]}))
    return report


def arguments(report: Path, file_lines: int = 90, file_branches: int = 80) -> list[str]:
    """Returns coverage_floor.py's arguments for a report, with floors of 95 and 85 for the totals
    and the given floors for every file."""
    return [
        "--coverage",
        str(report),
        "--project",
        str(PROJECT),
        "--lines",
        "95",
        "--branches",
        "85",
        "--file-lines",
        str(file_lines),
        "--file-branches",
        str(file_branches),
    ]


def test_coverage_at_its_floors_passes(tmp_path: Path) -> None:
    report = write_report(
        tmp_path,
        {"src/b.cpp": summary(90.0, 80.0), "src/a.cpp": summary(100.0, 87.5)},
        summary(95.0, 85.0),
    )
    assert coverage_floor.main(arguments(report)) == 0


def test_the_coverage_of_each_file_is_printed_in_path_order(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    report = write_report(
        tmp_path,
        {"src/b.cpp": summary(90.0, 80.0), "src/a.cpp": summary(100.0, 87.5)},
        summary(95.0, 85.0),
    )
    coverage_floor.main(arguments(report))
    assert capsys.readouterr().out.splitlines()[:2] == [
        "src/a.cpp: lines 100.00%, branches 87.50%",
        "src/b.cpp: lines 90.00%, branches 80.00%",
    ]


def test_the_totals_are_printed_with_their_floors_and_those_of_every_file(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    report = write_report(tmp_path, {}, summary(95.0, 85.0))
    coverage_floor.main(arguments(report))
    assert capsys.readouterr().out == (
        "total: lines 95.00% (floor 95%), branches 85.00% (floor 85%); "
        "every file: lines 90%, branches 80%\n"
    )


def test_line_coverage_below_its_floor_fails(tmp_path: Path) -> None:
    report = write_report(tmp_path, {}, summary(94.99, 90.0))
    assert coverage_floor.main(arguments(report)) == 1


def test_branch_coverage_below_its_floor_fails(tmp_path: Path) -> None:
    report = write_report(tmp_path, {}, summary(99.0, 84.99))
    assert coverage_floor.main(arguments(report)) == 1


def test_a_file_below_the_line_floor_of_every_file_fails(tmp_path: Path) -> None:
    report = write_report(tmp_path, {"src/a.cpp": summary(89.99, 90.0)}, summary(99.0, 99.0))
    assert coverage_floor.main(arguments(report)) == 1


def test_a_file_below_the_line_floor_of_every_file_is_marked(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    report = write_report(tmp_path, {"src/a.cpp": summary(89.99, 90.0)}, summary(99.0, 99.0))
    coverage_floor.main(arguments(report))
    assert capsys.readouterr().out.startswith(
        "src/a.cpp: lines 89.99%, branches 90.00%, below the floor of every file\n"
    )


def test_a_file_below_the_branch_floor_of_every_file_fails(tmp_path: Path) -> None:
    report = write_report(tmp_path, {"src/a.cpp": summary(99.0, 79.99)}, summary(99.0, 99.0))
    assert coverage_floor.main(arguments(report)) == 1


def test_a_file_without_branches_reaches_the_branch_floor_of_every_file(tmp_path: Path) -> None:
    report = write_report(
        tmp_path, {"src/a.hpp": summary(100.0, 0.0, branch_count=0)}, summary(99.0, 99.0)
    )
    assert coverage_floor.main(arguments(report)) == 0


def test_a_file_without_branches_is_printed_as_having_none(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    report = write_report(
        tmp_path, {"src/a.hpp": summary(100.0, 0.0, branch_count=0)}, summary(99.0, 99.0)
    )
    coverage_floor.main(arguments(report))
    assert capsys.readouterr().out.startswith("src/a.hpp: lines 100.00%, no branches\n")
