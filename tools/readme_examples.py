"""Runs every example of a README and fails on any difference between what it writes and what the
README shows: the commands of its sessions, its listings of recorded cases' files, and its library
consumer, written, built and run as its library section shows."""

import argparse
import difflib
import re
import shlex
import subprocess
import sys
import tempfile
from collections.abc import Iterator, Mapping, Sequence
from pathlib import Path
from typing import NamedTuple

# The heading of the section that lists, builds and runs the library consumer.
LIBRARY_SECTION = "Use as a library"

# The name under which the workspace holds the mkatoms source tree.
SOURCE_TREE = "mkatoms"

# The line that opens and closes a fenced block.
FENCE = "```"

# What begins each command of a session.
PROMPT = "$ "

# The command that writes the exit status of the command before it.
EXIT_STATUS = "echo $?"

# What separates a solver command from the program that reads what the solver prints.
PIPE = " | "

# The search path of every command: the system's.
SYSTEM_PATH = "/usr/bin:/bin"

# The exit status that a shell gives a command whose program it cannot run.
CANNOT_RUN = 127

# The files of a recorded case that a pipeline reads: its solver command and its transcript.
COMMAND_FILE = "command"
TRANSCRIPT_FILE = "output.txt"

# A heading, and its text.
HEADING = re.compile(r"#+ (.+)")

# A link to a recorded case, and the case's directory.
CASE_LINK = re.compile(r"\]\((tests/transcripts/[^/()\s]+/[^/()\s]+)/?\)")

# The paragraph before a listing, which names its file in code font, and the file's name.
LABEL = re.compile(r"`([^`]+)`:")


class UnrunnableExample(Exception):
    """An example that cannot be run as the README shows it: the line it stands on, if one does,
    and why."""

    def __init__(self, line_number: int | None, reason: str) -> None:
        super().__init__(reason)
        self.line_number = line_number
        self.reason = reason


class Difference(NamedTuple):
    """A difference between what an example writes and what the README shows: the example's line,
    and the explanation of how they differ."""

    line_number: int
    explanation: str


class Completion(NamedTuple):
    """The completion of a command: what it wrote, its output and diagnostics in turn, and its exit
    status."""

    written: bytes
    status: int


class Workspace(NamedTuple):
    """The directory where every command runs, which holds the source tree and the consumer's
    files, and the executable of each program that a command names."""

    directory: Path
    programs: Mapping[str, Path]


class Block(NamedTuple):
    """A fenced block of a README: the line its fence opens, its language, its lines, the file that
    its label names, if it has one, the section it lies in, and the recorded case named last before
    it, if one was."""

    line_number: int
    language: str
    lines: tuple[str, ...]
    label: str | None
    section: str
    case: Path | None


class Context(NamedTuple):
    """What a README's text has stated by a line outside its blocks: the section that the line lies
    in, the recorded case named last, and the last line that is not blank."""

    section: str
    case: Path | None
    last_text: str

    def after(self, line: str, root: Path) -> "Context":
        """Returns the context after a line, whose links name recorded cases under root."""
        heading = HEADING.fullmatch(line)
        cases = CASE_LINK.findall(line)
        return Context(
            section=heading[1] if heading else self.section,
            case=root / cases[-1] if cases else self.case,
            last_text=line if line.strip() else self.last_text,
        )


def case_name(case: Path) -> str:
    """Returns the name of a recorded case: its solver's directory and its own, as in clingo/opt."""
    return f"{case.parent.name}/{case.name}"


def plain_environment() -> dict[str, str]:
    """Returns the environment of every command: a home directory and the system's search path."""
    return {"HOME": str(Path.home()), "PATH": SYSTEM_PATH}


def words_of(typed: str, line_number: int) -> list[str]:
    """Returns the words of a command as typed, a program and its arguments, as a shell reads them;
    refuses a command that names no program or that a shell cannot read."""
    try:
        words = shlex.split(typed)
    except ValueError as failure:
        raise UnrunnableExample(line_number, f"{typed} is not a command: {failure}") from failure
    if not words:
        raise UnrunnableExample(line_number, "a command names no program")
    return words


def run_program(
    words: Sequence[str], given: bytes, line_number: int, workspace: Workspace
) -> Completion:
    """Runs a program, given its words and its input, in the workspace, as a shell would."""
    program = words[0]
    if program in workspace.programs:
        executable = workspace.programs[program]
    elif "/" in program and not Path(program).is_absolute():
        executable = workspace.directory / program
    else:
        raise UnrunnableExample(line_number, f"no program {program} runs here")
    try:
        ran = subprocess.run(
            [str(executable), *words[1:]],
            input=given,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            cwd=workspace.directory,
            env=plain_environment(),
            check=False,
        )
    except OSError as failure:
        return Completion(f"{program}: {failure.strerror}\n".encode(), CANNOT_RUN)
    return Completion(ran.stdout, ran.returncode)


def written_otherwise(typed: str, shown: str, written: bytes) -> str:
    """Returns how what a command wrote differs from what the README shows after it."""
    lines = difflib.unified_diff(
        shown.splitlines(keepends=True),
        written.decode(errors="backslashreplace").splitlines(keepends=True),
        fromfile="shown",
        tofile="written",
    )
    return f"{typed}\n" + "".join(lines)


class Command(NamedTuple):
    """A command of a session: the line it stands on, the command as typed after its prompt, and
    what the README shows that it writes."""

    line_number: int
    typed: str
    shown: str

    def run(
        self, case: Path | None, previous: Completion | None, workspace: Workspace
    ) -> Completion:
        """Runs the command after the previous one of its session, reading, if it is a pipeline,
        the transcript of a recorded case."""
        if self.typed == EXIT_STATUS:
            if previous is None:
                raise UnrunnableExample(self.line_number, f"no command comes before {EXIT_STATUS}")
            return Completion(f"{previous.status}\n".encode(), 0)
        solver, _pipe, invocation = self.typed.rpartition(PIPE)
        given = self.transcript(solver, case) if solver else b""
        return run_program(
            words_of(invocation, self.line_number), given, self.line_number, workspace
        )

    def transcript(self, solver: str, case: Path | None) -> bytes:
        """Returns the transcript that a pipeline reads: the one that its recorded case records for
        its solver command."""
        if case is None:
            raise UnrunnableExample(
                self.line_number, "a pipeline before any recorded case is named"
            )
        if not all((case / name).is_file() for name in (COMMAND_FILE, TRANSCRIPT_FILE)):
            explanation = f"{case_name(case)} records no solver command and transcript"
            raise UnrunnableExample(self.line_number, explanation)
        recorded = (case / COMMAND_FILE).read_text().removesuffix("\n")
        if recorded != solver:
            explanation = f"{case_name(case)} records {recorded}, not {solver}"
            raise UnrunnableExample(self.line_number, explanation)
        return (case / TRANSCRIPT_FILE).read_bytes()


class Session(NamedTuple):
    """A console block: its commands, and the recorded case whose transcript its pipelines read."""

    commands: tuple[Command, ...]
    case: Path | None

    def run(self, workspace: Workspace) -> list[Difference]:
        """Runs each command in turn, returning each that writes other than the README shows."""
        found: list[Difference] = []
        previous: Completion | None = None
        for command in self.commands:
            completion = command.run(self.case, previous, workspace)
            if completion.written != command.shown.encode():
                explanation = written_otherwise(command.typed, command.shown, completion.written)
                found.append(Difference(command.line_number, explanation))
            previous = completion
        return found


class CaseListing(NamedTuple):
    """A listing of a recorded case's file: the line of its block, the file, and its text."""

    line_number: int
    path: Path
    text: str

    def run(self, workspace: Workspace) -> list[Difference]:
        """Returns how the file differs from the listing, if it does."""
        if not self.path.is_file():
            explanation = f"{case_name(self.path.parent)} holds no {self.path.name}"
            return [Difference(self.line_number, explanation)]
        if self.path.read_text() != self.text:
            return [Difference(self.line_number, f"{self.path.name} differs from its listing")]
        return []


class ConsumerListing(NamedTuple):
    """A listing of a file of the library consumer: the line of its block, the file's name, and
    its text."""

    line_number: int
    name: str
    text: str

    def run(self, workspace: Workspace) -> list[Difference]:
        """Writes the file into the workspace, in its directory there."""
        path = workspace.directory / self.name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(self.text)
        return []


class BuildCommand(NamedTuple):
    """A command that builds the library consumer: the line it stands on, and the command as
    typed."""

    line_number: int
    typed: str

    def run(self, workspace: Workspace) -> list[Difference]:
        """Runs the command in the workspace, returning its failure, if it fails."""
        words = words_of(self.typed, self.line_number)
        completion = run_program(words, b"", self.line_number, workspace)
        if completion.status != 0:
            written = completion.written.decode(errors="backslashreplace")
            explanation = f"{self.typed} exits {completion.status}:\n{written}"
            return [Difference(self.line_number, explanation)]
        return []


# An example of a README.
Example = Session | CaseListing | ConsumerListing | BuildCommand


def block_lines(lines: Iterator[tuple[int, str]], opened: int) -> tuple[str, ...]:
    """Takes from lines those of the block whose fence opens at a line, and its closing fence."""
    taken: list[str] = []
    for _line_number, line in lines:
        if line == FENCE:
            return tuple(taken)
        taken.append(line)
    raise UnrunnableExample(opened, "the block is not closed")


def blocks_in(readme: str, root: Path) -> list[Block]:
    """Returns the fenced blocks of a README, whose links name recorded cases under root."""
    lines = iter(enumerate(readme.splitlines(), start=1))
    context = Context(section="", case=None, last_text="")
    blocks = []
    for line_number, line in lines:
        if not line.startswith(FENCE):
            context = context.after(line, root)
            continue
        label = LABEL.fullmatch(context.last_text)
        blocks.append(
            Block(
                line_number=line_number,
                language=line.removeprefix(FENCE).strip(),
                lines=block_lines(lines, line_number),
                label=label[1] if label else None,
                section=context.section,
                case=context.case,
            )
        )
        context = context._replace(last_text="")
    return blocks


def text_of(block: Block) -> str:
    """Returns the text of a block's lines, each ending with a newline."""
    return "".join(f"{line}\n" for line in block.lines)


def commands_in(block: Block) -> tuple[Command, ...]:
    """Returns the commands of a console block, each with the lines shown after it."""
    starts = [index for index, line in enumerate(block.lines) if line.startswith(PROMPT)]
    if starts[:1] != [0]:
        raise UnrunnableExample(block.line_number, "the session does not begin with a command")
    return tuple(
        Command(
            line_number=block.line_number + 1 + start,
            typed=block.lines[start].removeprefix(PROMPT),
            shown="".join(f"{line}\n" for line in block.lines[start + 1 : end]),
        )
        for start, end in zip(starts, [*starts[1:], len(block.lines)], strict=True)
    )


def case_listing(block: Block, name: str) -> CaseListing:
    """Returns the listing of a file of the recorded case named last before its block."""
    if block.case is None:
        raise UnrunnableExample(block.line_number, f"a listing of {name} before any recorded case")
    return CaseListing(block.line_number, block.case / name, text_of(block))


def consumer_listing(block: Block, name: str) -> ConsumerListing:
    """Returns the listing of a file of the consumer, which lies in the workspace."""
    if Path(name).is_absolute() or ".." in Path(name).parts:
        raise UnrunnableExample(block.line_number, f"{name} lies outside the workspace")
    return ConsumerListing(block.line_number, name, text_of(block))


def examples_of(block: Block) -> list[Example]:
    """Returns the examples that a block shows: a listing, a session, or, in the library section,
    the commands that build the consumer; none for any other block."""
    in_library = block.section == LIBRARY_SECTION
    if block.label is not None:
        listing = consumer_listing if in_library else case_listing
        return [listing(block, block.label)]
    if block.language == "console":
        return [Session(commands_in(block), block.case)]
    if block.language == "sh" and in_library:
        return [
            BuildCommand(block.line_number + offset, line)
            for offset, line in enumerate(block.lines, start=1)
            if line.strip()
        ]
    return []


def require_consumer(blocks: Sequence[Block]) -> None:
    """Refuses a README whose library section does not list, build and run the consumer."""
    library = [block for block in blocks if block.section == LIBRARY_SECTION]
    lists = any(block.label is not None for block in library)
    builds = any(block.language == "sh" and block.label is None for block in library)
    runs = any(block.language == "console" for block in library)
    if not (lists and builds and runs):
        raise UnrunnableExample(
            None, f'the section "{LIBRARY_SECTION}" does not list, build and run the consumer'
        )


class Findings(NamedTuple):
    """What running a README's examples found: how many examples it ran, and each difference."""

    examples: int
    differences: list[Difference]


def run_readme(readme: Path, programs: Mapping[str, Path]) -> Findings:
    """Runs every example of a README in a fresh workspace, with the executables of the programs
    that its commands name."""
    root = readme.parent.absolute()
    blocks = blocks_in(readme.read_text(), root)
    require_consumer(blocks)
    examples = [example for block in blocks for example in examples_of(block)]
    with tempfile.TemporaryDirectory(prefix="readme-examples-") as directory:
        workspace = Workspace(Path(directory), programs)
        (workspace.directory / SOURCE_TREE).symlink_to(root, target_is_directory=True)
        differences = [found for example in examples for found in example.run(workspace)]
    shown = (len(example.commands) if isinstance(example, Session) else 1 for example in examples)
    return Findings(sum(shown), differences)


def main(arguments: Sequence[str]) -> int:
    """Runs every example of a README, printing each difference, and fails if there is one."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--readme", type=Path, required=True, help="the README")
    parser.add_argument("--mkatoms", type=Path, required=True, help="the mkatoms its commands run")
    parser.add_argument("--cmake", type=Path, required=True, help="the CMake that its build runs")
    options = parser.parse_args(arguments)
    readme: Path = options.readme
    programs = {"mkatoms": options.mkatoms.absolute(), "cmake": options.cmake.absolute()}
    try:
        findings = run_readme(readme, programs)
    except UnrunnableExample as unrunnable:
        located = "" if unrunnable.line_number is None else f"{unrunnable.line_number}:"
        print(f"{readme.name}:{located} {unrunnable.reason}", file=sys.stderr)
        return 1
    for difference in findings.differences:
        print(f"{readme.name}:{difference.line_number}: {difference.explanation}", file=sys.stderr)
    if findings.differences:
        return 1
    print(f"{readme.name}: {findings.examples} examples as shown")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
