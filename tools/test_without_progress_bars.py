"""Tests of without_progress_bars.py, on lines that Mull writes."""

import subprocess
import sys
from pathlib import Path

import pytest
import without_progress_bars

# The filter, run as a program.
FILTER = Path(__file__).with_name("without_progress_bars.py")


@pytest.mark.parametrize(
    "line",
    [
        "       [--------------------------------] 1/842. 0ms",
        "       [##############------------------] 384/842. 9m33.1s",
        "       [################################] 842/842. Finished in 5ms",
    ],
)
def test_a_progress_bar_is_dropped(line: str) -> None:
    assert without_progress_bars.is_progress_bar(line)


@pytest.mark.parametrize(
    "line",
    [
        "[warning] Survived: Replaced std::unreachable() with",
        "[info] Running mutants (threads: 8)",
        "warning: argument unused during compilation: '-c'",
        "       [####----] 3/8. 5ms, and then a message",
    ],
)
def test_a_message_is_kept(line: str) -> None:
    assert not without_progress_bars.is_progress_bar(line)


def test_the_input_is_copied_without_its_progress_bars() -> None:
    written = (
        "[info] Running mutants (threads: 8)\n"
        "       [####----] 3/8. 5ms\n"
        "[warning] a message\n"
        "       [########] 8/8. Finished in 9ms\n"
    )
    copied = subprocess.run(
        [sys.executable, str(FILTER)], input=written, capture_output=True, text=True, check=True
    )
    assert copied.stdout == "[info] Running mutants (threads: 8)\n[warning] a message\n"
