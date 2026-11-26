"""Prints the line and branch coverage of each file of llvm-cov's report and of their totals, and
fails unless the totals reach their floors and every file reaches the floors of every file."""

import argparse
import json
import sys
from collections.abc import Sequence
from pathlib import Path
from typing import Any, NamedTuple


class Coverage(NamedTuple):
    """The percentage of lines that ran, and of branches taken, if there are any branches."""

    lines: float
    branches: float | None

    def reaches(self, lines: int, branches: int) -> bool:
        """Whether the coverage reaches floors of lines and branches, as one without branches does
        for branches."""
        return self.lines >= lines and (self.branches is None or self.branches >= branches)

    def __str__(self) -> str:
        if self.branches is None:
            return f"lines {self.lines:.2f}%, no branches"
        return f"lines {self.lines:.2f}%, branches {self.branches:.2f}%"


def coverage_of(summary: dict[str, Any]) -> Coverage:
    """Returns the coverage that a summary of llvm-cov's export states."""
    branches = summary["branches"]
    return Coverage(
        lines=float(summary["lines"]["percent"]),
        branches=float(branches["percent"]) if branches["count"] else None,
    )


def main(arguments: Sequence[str]) -> int:
    """Prints each file's coverage and the totals', and fails if one is below its floor."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--coverage", type=Path, required=True, help="llvm-cov's JSON export")
    parser.add_argument(
        "--project", type=Path, required=True, help="the directory the files are named from"
    )
    parser.add_argument("--lines", type=int, required=True, help="the floor of the lines' total")
    parser.add_argument(
        "--branches", type=int, required=True, help="the floor of the branches' total"
    )
    parser.add_argument(
        "--file-lines", type=int, required=True, help="the floor of every file's lines"
    )
    parser.add_argument(
        "--file-branches", type=int, required=True, help="the floor of every file's branches"
    )
    options = parser.parse_args(arguments)
    report = json.loads(options.coverage.read_text())["data"][0]
    project = options.project.resolve()
    files = sorted(
        (str(Path(each["filename"]).relative_to(project)), coverage_of(each["summary"]))
        for each in report["files"]
    )
    below = {
        path
        for path, coverage in files
        if not coverage.reaches(options.file_lines, options.file_branches)
    }
    for path, coverage in files:
        print(f"{path}: {coverage}" + (", below the floor of every file" if path in below else ""))
    totals = coverage_of(report["totals"])
    branch_total = "none" if totals.branches is None else f"{totals.branches:.2f}%"
    print(
        f"total: lines {totals.lines:.2f}% (floor {options.lines}%), "
        f"branches {branch_total} (floor {options.branches}%); "
        f"every file: lines {options.file_lines}%, branches {options.file_branches}%"
    )
    return 0 if totals.reaches(options.lines, options.branches) and not below else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
