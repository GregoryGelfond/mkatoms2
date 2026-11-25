"""Fails unless the line and branch coverage of llvm-cov's report reach their floors."""

import argparse
import json
import sys
from collections.abc import Sequence
from pathlib import Path


def main(arguments: Sequence[str]) -> int:
    """Prints the line and branch coverage, and fails if either is below its floor."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--coverage", type=Path, required=True, help="llvm-cov's JSON export"
    )
    parser.add_argument(
        "--lines", type=int, required=True, help="the floor of line coverage"
    )
    parser.add_argument(
        "--branches", type=int, required=True, help="the floor of branch coverage"
    )
    options = parser.parse_args(arguments)
    totals = json.loads(options.coverage.read_text())["data"][0]["totals"]
    lines = float(totals["lines"]["percent"])
    branches = float(totals["branches"]["percent"])
    print(
        f"lines {lines:.2f}% (floor {options.lines}%), "
        f"branches {branches:.2f}% (floor {options.branches}%)"
    )
    return 0 if lines >= options.lines and branches >= options.branches else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
