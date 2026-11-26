"""Copies standard input to standard output without the lines of Mull's progress bars, such as
"       [##############------------------] 384/842. 9m33.1s", so that every message remains."""

import re
import sys

# A line of Mull's progress bar: the bar, how many of how many are done, and the time taken.
PROGRESS_BAR = re.compile(r" *\[[#-]+\] \d+/\d+\. (Finished in )?\d[\d.hms]*")


def is_progress_bar(line: str) -> bool:
    """Whether a line, without its end, is a line of Mull's progress bar."""
    return PROGRESS_BAR.fullmatch(line) is not None


def main() -> int:
    """Copies each line of standard input but a progress bar's, as it arrives; a carriage return
    ends a line, as it does each step of a bar drawn on a terminal."""
    for line in sys.stdin:
        if not is_progress_bar(line.rstrip("\n")):
            sys.stdout.write(line)
            sys.stdout.flush()
    return 0


if __name__ == "__main__":
    sys.exit(main())
