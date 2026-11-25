"""Tests of coverage_floor.py, on small llvm-cov reports."""

import json
from pathlib import Path

import coverage_floor
import pytest


def write_report(tmp_path: Path, lines: float, branches: float) -> Path:
    """Writes llvm-cov's export with the totals of its line and branch coverage, in percent."""
    report = tmp_path / "coverage.json"
    totals = {"lines": {"percent": lines}, "branches": {"percent": branches}}
    report.write_text(json.dumps({"data": [{"files": [], "totals": totals}]}))
    return report


def arguments(report: Path, lines: int, branches: int) -> list[str]:
    """Returns coverage_floor.py's arguments for a report and floors."""
    return [
        "--coverage",
        str(report),
        "--lines",
        str(lines),
        "--branches",
        str(branches),
    ]


def test_coverage_at_its_floors_passes(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    report = write_report(tmp_path, lines=95.0, branches=85.0)
    assert coverage_floor.main(arguments(report, lines=95, branches=85)) == 0
    assert (
        capsys.readouterr().out
        == "lines 95.00% (floor 95%), branches 85.00% (floor 85%)\n"
    )


def test_line_coverage_below_its_floor_fails(tmp_path: Path) -> None:
    report = write_report(tmp_path, lines=94.99, branches=90.0)
    assert coverage_floor.main(arguments(report, lines=95, branches=85)) == 1


def test_branch_coverage_below_its_floor_fails(tmp_path: Path) -> None:
    report = write_report(tmp_path, lines=99.0, branches=84.99)
    assert coverage_floor.main(arguments(report, lines=95, branches=85)) == 1
