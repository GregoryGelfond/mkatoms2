"""Prints each function whose CRAP score reaches a threshold, from lizard's report of its
complexity and llvm-cov's report of its coverage, joined by file and line span."""

import argparse
import csv
import itertools
import json
import sys
from collections.abc import Mapping, Sequence
from dataclasses import dataclass
from pathlib import Path
from typing import NamedTuple

# The columns of lizard's CSV report, which has no header row.
LIZARD_COLUMNS = (
    "nloc",
    "complexity",
    "tokens",
    "parameters",
    "length",
    "location",
    "file",
    "function",
    "long_name",
    "first_line",
    "last_line",
)


class Segment(NamedTuple):
    """A segment of llvm-cov's export: where a region begins or ends, and its count."""

    line: int
    column: int
    execution_count: int
    has_count: bool
    region_entry: bool
    gap: bool


@dataclass(frozen=True)
class Function:
    """A function as lizard reports it: its name, file, first and last lines, and complexity."""

    name: str
    path: Path
    first_line: int
    last_line: int
    complexity: int


def crap(complexity: int, coverage: float) -> float:
    """Returns the CRAP score of a function of a complexity, a fraction of whose lines ran."""
    return complexity**2 * (1 - coverage) ** 3 + complexity


def line_ran(starting: Sequence[Segment], wrapping: Segment | None) -> bool | None:
    """Returns whether a line ran, as llvm-cov counts it from the segments that start on it and
    the one that wraps into it, or None for a line that is not mapped."""
    region_starts = [
        each for each in starting if each.has_count and each.region_entry and not each.gap
    ]
    starts_skipped = bool(starting) and not starting[0].has_count and starting[0].region_entry
    wrapped_counted = wrapping is not None and wrapping.has_count
    entered = any(each.has_count and each.region_entry for each in starting)
    if not entered and (starts_skipped or not (wrapped_counted or region_starts)):
        return None
    wrapped_count = wrapping.execution_count if wrapping is not None else 0
    return max([wrapped_count] + [each.execution_count for each in region_starts]) > 0


def line_coverage(segments: Sequence[Segment]) -> dict[int, bool]:
    """Returns whether each mapped line of a file ran, from the file's segments in order."""
    if not segments:
        return {}
    starting_on = {
        line: list(group) for line, group in itertools.groupby(segments, lambda each: each.line)
    }
    covered: dict[int, bool] = {}
    wrapping: Segment | None = None
    for line in range(segments[0].line, segments[-1].line + 1):
        starting = starting_on.get(line, [])
        ran = line_ran(starting, wrapping)
        if ran is not None:
            covered[line] = ran
        if starting:
            wrapping = starting[-1]
    return covered


def coverage_of(function: Function, coverage: Mapping[Path, Mapping[int, bool]]) -> float:
    """Returns the fraction of a function's mapped lines that ran, which is 0 if it has none."""
    lines = coverage.get(function.path.resolve(), {})
    ran = [
        lines[line] for line in range(function.first_line, function.last_line + 1) if line in lines
    ]
    return sum(ran) / len(ran) if ran else 0.0


def functions_in(lizard_report: Path) -> list[Function]:
    """Returns the functions of lizard's CSV report."""
    with lizard_report.open(newline="") as report:
        return [
            Function(
                name=row["function"],
                path=Path(row["file"]),
                first_line=int(row["first_line"]),
                last_line=int(row["last_line"]),
                complexity=int(row["complexity"]),
            )
            for row in csv.DictReader(report, fieldnames=LIZARD_COLUMNS)
        ]


def coverage_in(llvm_cov_report: Path) -> dict[Path, dict[int, bool]]:
    """Returns whether each mapped line of each file of llvm-cov's JSON export ran."""
    export = json.loads(llvm_cov_report.read_text())
    return {
        Path(file["filename"]).resolve(): line_coverage(
            [Segment(*each[:6]) for each in file["segments"]]
        )
        for file in export["data"][0]["files"]
    }


class Score(NamedTuple):
    """A function's CRAP score, with the fraction of its lines that ran."""

    function: Function
    coverage: float
    crap: float


def main(arguments: Sequence[str]) -> int:
    """Prints each function whose CRAP score reaches the threshold, and fails if there is one."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--lizard", type=Path, required=True, help="lizard's CSV report")
    parser.add_argument("--coverage", type=Path, required=True, help="llvm-cov's JSON export")
    parser.add_argument("--threshold", type=float, required=True, help="the least failing score")
    options = parser.parse_args(arguments)
    coverage = coverage_in(options.coverage)
    scores = [
        Score(function, covered, crap(function.complexity, covered))
        for function in functions_in(options.lizard)
        for covered in [coverage_of(function, coverage)]
    ]
    failing = [score for score in scores if score.crap >= options.threshold]
    for score in failing:
        print(
            f"{score.function.path}:{score.function.first_line}: {score.function.name}: "
            f"CRAP {score.crap:.1f}, complexity {score.function.complexity}, "
            f"coverage {score.coverage:.0%}"
        )
    return 1 if failing else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
