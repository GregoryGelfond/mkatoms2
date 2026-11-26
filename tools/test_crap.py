"""Tests of crap.py, on small lizard and llvm-cov reports."""

import json
from pathlib import Path

import crap
import pytest

# The source file that every report names.
SOURCE = Path("/project/src/stage.cpp")


def lizard_row(name: str, complexity: int, first: int, last: int) -> str:
    """Returns the line of lizard's CSV report for a function of SOURCE."""
    location = f"{name}@{first}-{last}@{SOURCE}"
    return f'1,{complexity},1,0,1,"{location}","{SOURCE}","{name}","{name}()",{first},{last}\n'


def region(line: int, count: int) -> list[crap.Segment]:
    """Returns the segments of a region that covers one line, run count times."""
    return [
        crap.Segment(line, 1, count, has_count=True, region_entry=True, gap=False),
        crap.Segment(line, 9, 0, has_count=False, region_entry=False, gap=False),
    ]


def write_reports(tmp_path: Path, rows: list[str], segments: list[crap.Segment]) -> list[str]:
    """Writes the reports of SOURCE and returns crap.py's arguments with a threshold of 10."""
    lizard = tmp_path / "lizard.csv"
    lizard.write_text("".join(rows))
    coverage = tmp_path / "coverage.json"
    files = [{"filename": str(SOURCE), "segments": segments}] if segments else []
    coverage.write_text(json.dumps({"data": [{"files": files}]}))
    return ["--lizard", str(lizard), "--coverage", str(coverage), "--threshold", "10"]


def test_complexity_4_without_coverage_scores_20() -> None:
    assert crap.crap(4, 0.0) == 20


def test_complexity_3_with_full_coverage_scores_3() -> None:
    assert crap.crap(3, 1.0) == 3


def test_complexity_10_with_half_coverage_scores_22_5() -> None:
    assert crap.crap(10, 0.5) == 22.5


def test_a_line_is_covered_when_a_region_that_starts_on_it_ran() -> None:
    assert crap.line_coverage(region(3, 1)) == {3: True}


def test_a_line_is_uncovered_when_its_region_never_ran() -> None:
    assert crap.line_coverage(region(3, 0)) == {3: False}


def test_a_line_takes_the_count_of_the_region_that_wraps_into_it() -> None:
    wrapping = [
        crap.Segment(3, 1, 2, has_count=True, region_entry=True, gap=False),
        crap.Segment(5, 2, 0, has_count=False, region_entry=False, gap=False),
    ]
    assert crap.line_coverage(wrapping) == {3: True, 4: True, 5: True}


def test_a_line_where_a_skipped_region_starts_is_not_mapped() -> None:
    skipped = [
        crap.Segment(3, 1, 0, has_count=False, region_entry=True, gap=False),
        crap.Segment(4, 1, 0, has_count=False, region_entry=False, gap=False),
    ]
    assert crap.line_coverage(skipped) == {}


def test_a_gap_region_that_starts_on_a_line_gives_it_no_count() -> None:
    segments = [
        crap.Segment(3, 1, 0, has_count=True, region_entry=True, gap=False),
        crap.Segment(4, 5, 3, has_count=True, region_entry=True, gap=True),
        crap.Segment(4, 9, 0, has_count=False, region_entry=False, gap=False),
    ]
    assert crap.line_coverage(segments) == {3: False, 4: False}


def test_a_line_where_a_counted_region_starts_is_mapped_after_a_skipped_one() -> None:
    segments = [
        crap.Segment(3, 1, 0, has_count=False, region_entry=True, gap=False),
        crap.Segment(3, 5, 2, has_count=True, region_entry=True, gap=False),
        crap.Segment(3, 9, 0, has_count=False, region_entry=False, gap=False),
    ]
    assert crap.line_coverage(segments) == {3: True}


def test_a_line_takes_the_largest_count_of_the_regions_that_start_on_it() -> None:
    segments = [
        crap.Segment(3, 1, 0, has_count=True, region_entry=True, gap=False),
        crap.Segment(3, 5, 4, has_count=True, region_entry=True, gap=False),
        crap.Segment(3, 9, 0, has_count=True, region_entry=True, gap=False),
        crap.Segment(3, 12, 0, has_count=False, region_entry=False, gap=False),
    ]
    assert crap.line_coverage(segments) == {3: True}


def test_a_function_half_of_whose_lines_ran_has_coverage_one_half() -> None:
    segments = region(10, 5) + region(11, 5) + region(12, 0) + region(13, 0)
    function = crap.Function("stage", SOURCE, 10, 13, 10)
    assert crap.coverage_of(function, {SOURCE: crap.line_coverage(segments)}) == 0.5


def test_a_function_missing_from_the_coverage_data_is_uncovered() -> None:
    function = crap.Function("stage", SOURCE, 10, 13, 4)
    assert crap.coverage_of(function, {}) == 0.0


def test_a_function_whose_score_reaches_the_threshold_fails(tmp_path: Path) -> None:
    arguments = write_reports(tmp_path, [lizard_row("stage", 4, 10, 13)], region(10, 0))
    assert crap.main(arguments) == 1


def test_a_function_whose_score_reaches_the_threshold_is_printed(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    arguments = write_reports(tmp_path, [lizard_row("stage", 4, 10, 13)], region(10, 0))
    crap.main(arguments)
    assert capsys.readouterr().out == f"{SOURCE}:10: stage: CRAP 20.0, complexity 4, coverage 0%\n"


def test_a_function_whose_score_is_the_threshold_fails(tmp_path: Path) -> None:
    arguments = write_reports(tmp_path, [lizard_row("stage", 10, 10, 10)], region(10, 1))
    assert crap.main(arguments) == 1


def test_a_function_whose_score_is_the_threshold_is_printed(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    arguments = write_reports(tmp_path, [lizard_row("stage", 10, 10, 10)], region(10, 1))
    crap.main(arguments)
    assert (
        capsys.readouterr().out == f"{SOURCE}:10: stage: CRAP 10.0, complexity 10, coverage 100%\n"
    )


def test_functions_whose_scores_stay_below_the_threshold_pass(tmp_path: Path) -> None:
    arguments = write_reports(tmp_path, [lizard_row("stage", 3, 10, 10)], region(10, 1))
    assert crap.main(arguments) == 0


def test_functions_whose_scores_stay_below_the_threshold_are_not_printed(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    arguments = write_reports(tmp_path, [lizard_row("stage", 3, 10, 10)], region(10, 1))
    crap.main(arguments)
    assert capsys.readouterr().out == ""


def test_a_function_missing_from_the_coverage_report_fails(tmp_path: Path) -> None:
    arguments = write_reports(tmp_path, [lizard_row("stage", 4, 10, 13)], [])
    assert crap.main(arguments) == 1


def test_a_function_missing_from_the_coverage_report_is_scored_as_uncovered(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    arguments = write_reports(tmp_path, [lizard_row("stage", 4, 10, 13)], [])
    crap.main(arguments)
    assert "CRAP 20.0" in capsys.readouterr().out
