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
from itertools import takewhile
from pathlib import Path
from typing import NamedTuple

# The heading of the section that lists, builds and runs the library consumer.
LIBRARY_SECTION = "Use as a library"

# The heading of the section whose block gives the commands that build and install mkatoms.
INSTALL_SECTION = "Installation"

# The README's blocks that are shown and never run, each named by its section and its language.
SHOWN_BLOCKS = frozenset({("Development", "sh"), ("Layout", "text")})

# The language of a session's block, and that of a block of shell commands.
SESSION_LANGUAGE = "console"
SHELL_LANGUAGE = "sh"

# The directory that holds the recorded cases.
RECORDED_CASES = "tests/transcripts"

# The script of the plain build, in the source tree, which runs the commands of the install block.
PLAIN_BUILD = Path("tools/plain-build.sh")

# The word by which the plain build's script runs CMake.
PLAIN_BUILD_CMAKE = "$cmake"

# The options of a CMake command whose value is a build directory, in which the install block and
# the plain build may differ.
BUILD_DIRECTORY_OPTIONS = frozenset({"-B", "--build", "--install"})

# What stands for a build directory when the install block and the plain build are compared.
ANY_BUILD_DIRECTORY = "DIR"

# The option whose value is the prefix, in which they may differ too.
PREFIX_OPTION = "--prefix"

# The option whose value is the plain build's number of parallel jobs, which the install block
# does not give.
PARALLEL_OPTION = "--parallel"

# The characters of a shell's operators, such as ")" and ">", which end the words of a command.
SHELL_OPERATORS = "();<>|&"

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

# The exit status of a command whose program does not exist, and of one whose program exists but
# cannot be executed.
NOT_FOUND = 127
NOT_EXECUTABLE = 126

# The most seconds that a command may run.
COMMAND_SECONDS: float = 600

# The files of a recorded case that a pipeline reads: its solver command and its transcript.
COMMAND_FILE = "command"
TRANSCRIPT_FILE = "output.txt"

# A heading, and its text.
HEADING = re.compile(r"#+ (.+)")

# What begins a fence of either kind: backticks or tildes.
FENCE_OPENINGS = (FENCE, "~~~")

# What is set aside, as many times as it occurs, before a line of text is read for a command, a
# fence or HTML: indentation, a block quote's ">", and a list item's marker, "-", "*" or "+", or
# digits and "." or ")", followed by a space or a tab.
CONTAINER_MARKERS = re.compile(r"\A(?:[ \t]|>|[-*+](?=[ \t])|\d+[.)](?=[ \t]))*")

# What begins HTML, which the check does not read.
HTML_OPENING = "<"

# What divides a line into the cells of a table row, unless it is escaped as "\\|".
CELL_SEPARATOR = re.compile(r"(?<!\\)\|")

# A link written [text](target), with no title, and its target.
LINK = re.compile(r"\[[^\]]*\]\(([^()\s]*)\)")

# The target of a link to a recorded case: the case's directory.
CASE_TARGET = re.compile(r"tests/transcripts/[^/()\s]+/[^/()\s]+/?")

# The paragraph before a listing, which names its file in code font, and the file's name.
LABEL = re.compile(r"`([^`]+)`:")


class Halt(Exception):
    """What stops the check: README text that it cannot read, an example that it cannot run as the
    README shows it, or a README that lacks an example it must show; the line it stands on, if one
    does, and why."""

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


class FencedBlock(NamedTuple):
    """A fenced block of a README, as it reads: the line its fence opens, its language, its lines,
    the file that its label names, if it has one, the section it lies in, and the recorded case
    named last before it, if one was."""

    line_number: int
    language: str
    lines: tuple[str, ...]
    label: str | None
    section: str
    case: Path | None


def recorded_case_at(target: str, line_number: int, root: Path) -> Path:
    """Returns the recorded case under root that a link's target names; fails on a target that
    names none."""
    if not CASE_TARGET.fullmatch(target):
        explanation = f"a link into {RECORDED_CASES} that names no recorded case: {target}"
        raise Halt(line_number, explanation)
    case = root / target.rstrip("/")
    if not (case / TRANSCRIPT_FILE).is_file():
        raise Halt(line_number, f"{target} holds no recorded case")
    return case


def cases_linked_in(line: str, line_number: int, root: Path) -> list[Path]:
    """Returns the recorded cases that the links of a line name, in order; fails on a link into the
    recorded cases that names none, and on any mention of them that lies outside a link to them or
    to one of them."""
    links = [link for link in LINK.finditer(line) if RECORDED_CASES in link[1]]
    for mention in re.finditer(re.escape(RECORDED_CASES), line):
        if not any(link.start() <= mention.start() < link.end() for link in links):
            explanation = f"{RECORDED_CASES} is named other than by a link, [text](target), to it"
            raise Halt(line_number, explanation)
    return [
        recorded_case_at(link[1], line_number, root)
        for link in links
        if link[1].rstrip("/") != RECORDED_CASES
    ]


class Context(NamedTuple):
    """What a README's text has stated by a line outside its blocks: the section that the line lies
    in, the recorded case linked last, the paragraph being read, and the paragraph before it."""

    section: str
    case: Path | None
    paragraph: tuple[str, ...]
    last_paragraph: tuple[str, ...]

    def after(self, line: str, line_number: int, root: Path) -> "Context":
        """Returns the context after a line of text, a heading's included, whose links name
        recorded cases under root."""
        cases = cases_linked_in(line, line_number, root)
        case = cases[-1] if cases else self.case
        heading = HEADING.fullmatch(line)
        if heading:
            return Context(heading[1], case, (), ())
        if not line.strip():
            return self._replace(paragraph=(), last_paragraph=self.paragraph or self.last_paragraph)
        return self._replace(case=case, paragraph=(*self.paragraph, line))

    def label(self) -> str | None:
        """Returns the file that the paragraph before a block names, if that paragraph is the file's
        name in code font and a colon, and nothing else."""
        paragraph = self.paragraph or self.last_paragraph
        label = LABEL.fullmatch(paragraph[0]) if len(paragraph) == 1 else None
        return label[1] if label else None


def utf_8_text(written: bytes, line_number: int, subject: str) -> str:
    """Returns the text of bytes read as UTF-8; fails, at a line, on a subject whose bytes are not
    UTF-8."""
    try:
        return written.decode("utf-8")
    except UnicodeDecodeError as failure:
        raise Halt(line_number, f"{subject} is not UTF-8") from failure


def readme_text(readme: bytes) -> str:
    """Returns the text of a README; fails, at its line, on a byte that is not UTF-8."""
    try:
        return readme.decode("utf-8")
    except UnicodeDecodeError as failure:
        line_number = readme[: failure.start].count(b"\n") + 1
        raise Halt(line_number, "the line is not UTF-8") from failure


def case_name(case: Path) -> str:
    """Returns the name of a recorded case: its solver's directory and its own, as in clingo/opt."""
    return f"{case.parent.name}/{case.name}"


def inside_workspace(path: Path, workspace: Workspace) -> bool:
    """Whether a path, its links followed, lies in the workspace's own directory, and not through
    the source tree's link."""
    return path.resolve().is_relative_to(workspace.directory.resolve())


def plain_environment() -> dict[str, str]:
    """Returns the environment of every command: a home directory and the system's search path."""
    return {"HOME": str(Path.home()), "PATH": SYSTEM_PATH}


def words_of(typed: str, line_number: int) -> list[str]:
    """Returns the words of a command as typed, a program and its arguments, as a shell reads them;
    fails on a command that names no program or that a shell cannot read."""
    try:
        words = shlex.split(typed)
    except ValueError as failure:
        raise Halt(line_number, f"{typed} is not a command: {failure}") from failure
    if not words:
        raise Halt(line_number, "a command names no program")
    return words


def run_program(
    words: Sequence[str], given: bytes, line_number: int, workspace: Workspace
) -> Completion:
    """Runs a program, given its words and its input, in the workspace; a program that does not
    exist writes its name and why and exits NOT_FOUND, and one that exists but cannot be executed,
    a script whose interpreter is missing among them, writes its name, that it cannot be executed,
    and why, and exits NOT_EXECUTABLE."""
    program = words[0]
    if program in workspace.programs:
        executable = workspace.programs[program]
    elif "/" in program:
        executable = workspace.directory / program
        if not inside_workspace(executable, workspace):
            raise Halt(line_number, f"{program} lies outside the workspace")
    else:
        raise Halt(line_number, f"no program {program} runs here")
    try:
        ran = subprocess.run(
            [str(executable), *words[1:]],
            input=given,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            cwd=workspace.directory,
            env=plain_environment(),
            check=False,
            timeout=COMMAND_SECONDS,
        )
    except subprocess.TimeoutExpired as failure:
        explanation = f"{program} runs past {COMMAND_SECONDS:g} seconds"
        raise Halt(line_number, explanation) from failure
    except OSError as failure:
        if not executable.exists():
            return Completion(f"{program}: {failure.strerror}\n".encode(), NOT_FOUND)
        explanation = f"{program}: cannot be executed: {failure.strerror}\n"
        return Completion(explanation.encode(), NOT_EXECUTABLE)
    return Completion(ran.stdout, ran.returncode)


def written_otherwise(typed: str, shown: str, written: str) -> str:
    """Returns how what a command wrote differs from what the README shows after it."""
    lines = difflib.unified_diff(
        shown.splitlines(keepends=True),
        written.splitlines(keepends=True),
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
                raise Halt(self.line_number, f"no command comes before {EXIT_STATUS}")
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
            raise Halt(self.line_number, "a pipeline before any recorded case is named")
        if not (case / COMMAND_FILE).is_file():
            raise Halt(self.line_number, f"{case_name(case)} records no solver command")
        command_file = (case / COMMAND_FILE).read_bytes()
        recorded = utf_8_text(command_file, self.line_number, f"{case_name(case)}'s command")
        recorded = recorded.removesuffix("\n")
        if recorded != solver:
            explanation = f"{case_name(case)} records {recorded}, not {solver}"
            raise Halt(self.line_number, explanation)
        return (case / TRANSCRIPT_FILE).read_bytes()


class Session(NamedTuple):
    """A console block: its commands, and the recorded case whose transcript its pipelines read."""

    commands: tuple[Command, ...]
    case: Path | None

    def run(self, workspace: Workspace) -> Iterator[Difference | None]:
        """Runs each command in turn, its example, yielding for each how it writes other than the
        README shows, or None if it writes what the README shows; halts on a command whose output
        is not UTF-8."""
        previous: Completion | None = None
        for command in self.commands:
            completion = command.run(self.case, previous, workspace)
            written = utf_8_text(
                completion.written, command.line_number, f"{command.typed} writes text that"
            )
            yield (
                None
                if written == command.shown
                else Difference(
                    command.line_number, written_otherwise(command.typed, command.shown, written)
                )
            )
            previous = completion


class CaseListing(NamedTuple):
    """A listing of a recorded case's file: the line of its block, the file, and its text."""

    line_number: int
    path: Path
    text: str

    def run(self, workspace: Workspace) -> Iterator[Difference | None]:
        """Yields how the file differs from the listing, its one example, or None if the file holds
        the listing; halts on a file that is not UTF-8."""
        if not self.path.is_file():
            yield Difference(
                self.line_number, f"{case_name(self.path.parent)} holds no {self.path.name}"
            )
        elif utf_8_text(self.path.read_bytes(), self.line_number, self.path.name) != self.text:
            yield Difference(self.line_number, f"{self.path.name} differs from its listing")
        else:
            yield None


class ConsumerListing(NamedTuple):
    """A listing of a file of the library consumer: the line of its block, the file's name, and
    its text."""

    line_number: int
    name: str
    text: str

    def run(self, workspace: Workspace) -> Iterator[Difference | None]:
        """Writes the file into the workspace, in its directory there, and yields None, the listing
        being its one example; halts on a file outside the workspace, as in the source tree."""
        path = workspace.directory / self.name
        if not inside_workspace(path, workspace):
            raise Halt(self.line_number, f"{self.name} lies outside the workspace")
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(self.text)
        yield None


class BuildCommand(NamedTuple):
    """A command that builds the library consumer: the line it stands on, and the command as
    typed."""

    line_number: int
    typed: str

    def run(self, workspace: Workspace) -> Difference | None:
        """Runs the command in the workspace, returning its failure, or None if it succeeds."""
        words = words_of(self.typed, self.line_number)
        completion = run_program(words, b"", self.line_number, workspace)
        if completion.status == 0:
            return None
        written = completion.written.decode(errors="backslashreplace")
        return Difference(self.line_number, f"{self.typed} exits {completion.status}:\n{written}")


class ConsumerBuild(NamedTuple):
    """The block of commands that build the library consumer."""

    commands: tuple[BuildCommand, ...]

    def run(self, workspace: Workspace) -> Iterator[Difference | None]:
        """Runs each command in turn, its example, yielding for each its failure, or None if it
        succeeds."""
        for command in self.commands:
            yield command.run(workspace)


def without_option(words: Sequence[str], option: str) -> tuple[str, ...]:
    """Returns the words of a command without an option and the value after it."""
    if option not in words:
        return tuple(words)
    at = list(words).index(option)
    return (*words[:at], *words[at + 2 :])


def compared_command(words: Sequence[str]) -> tuple[str, ...]:
    """Returns a CMake command as the install block and the plain build are compared: with any build
    directory, and without its prefix."""
    directories = (
        ANY_BUILD_DIRECTORY if index > 0 and words[index - 1] in BUILD_DIRECTORY_OPTIONS else word
        for index, word in enumerate(words)
    )
    return without_option(tuple(directories), PREFIX_OPTION)


def plain_build_command(line: str) -> tuple[str, ...] | None:
    """Returns the CMake command that a line of the plain build's script runs, if it runs one, as
    compared with the install block: without the plain build's parallel jobs."""
    words = list(shlex.shlex(line, posix=True, punctuation_chars=SHELL_OPERATORS))
    if PLAIN_BUILD_CMAKE not in words:
        return None
    after_cmake = words[words.index(PLAIN_BUILD_CMAKE) + 1 :]
    arguments = takewhile(lambda word: not set(word) <= set(SHELL_OPERATORS), after_cmake)
    return compared_command(without_option(("cmake", *arguments), PARALLEL_OPTION))


def plain_build_commands(script: Path, line_number: int) -> list[tuple[str, ...]]:
    """Returns the CMake commands that the plain build's script runs, in order, as compared with the
    install block; fails on a script that is missing, or that cannot be read as shell commands."""
    if not script.is_file():
        raise Halt(line_number, f"no plain build at {PLAIN_BUILD}")
    try:
        commands = [plain_build_command(line) for line in script.read_text().splitlines()]
    except ValueError as failure:
        raise Halt(line_number, f"{PLAIN_BUILD} cannot be read: {failure}") from failure
    return [command for command in commands if command is not None]


def shown_commands(commands: Sequence[tuple[str, ...]]) -> str:
    """Returns CMake commands as a shell reads them, separated by semicolons."""
    return "; ".join(shlex.join(command) for command in commands)


class InstallBlock(NamedTuple):
    """The block of commands that build and install mkatoms: the line its fence opens, and its
    lines."""

    line_number: int
    lines: tuple[str, ...]

    def run(self, workspace: Workspace) -> Iterator[Difference | None]:
        """Yields how the block's commands, its one example, differ from those the plain build
        runs, but for their build directory, prefix and parallel jobs, or None if they do not."""
        plain = plain_build_commands(
            workspace.directory / SOURCE_TREE / PLAIN_BUILD, self.line_number
        )
        given = [
            compared_command(words_of(line, self.line_number + offset))
            for offset, line in enumerate(self.lines, start=1)
            if line.strip()
        ]
        yield (
            None
            if given == plain
            else Difference(
                self.line_number,
                f"the install block gives {shown_commands(given)}, "
                f"where the plain build runs {shown_commands(plain)}",
            )
        )


class ShownBlock(NamedTuple):
    """A block that the README shows and that the check never runs: the line its fence opens."""

    line_number: int

    def run(self, workspace: Workspace) -> Iterator[Difference | None]:
        """Runs nothing, and so yields nothing: the block holds no example."""
        yield from ()


# A block of a README, whatever its kind.
Block = Session | CaseListing | ConsumerListing | ConsumerBuild | InstallBlock | ShownBlock


def block_lines(lines: Iterator[tuple[int, str]], opened: int) -> tuple[str, ...]:
    """Takes from lines those of the block whose fence opens at a line, and its closing fence;
    fails on an indented closing fence, and on a block that is not closed."""
    taken: list[str] = []
    for line_number, line in lines:
        if line == FENCE:
            return tuple(taken)
        if line.lstrip() == FENCE:
            raise Halt(line_number, "a fence that is indented")
        taken.append(line)
    raise Halt(opened, "the block is not closed")


def contained_text(text: str) -> str:
    """Returns text without the containers that it begins with: its indentation, a block quote's
    markers and a list item's markers, as many times as they occur."""
    return CONTAINER_MARKERS.sub("", text, count=1)


def require_no_command(text: str, line_number: int) -> None:
    """Fails, at a line, on text that begins a fence, a command or HTML once its containers are set
    aside."""
    contained = contained_text(text)
    if contained.startswith(FENCE_OPENINGS):
        raise Halt(line_number, "a fence that is indented, quoted, listed, in a table or of tildes")
    if contained.startswith(PROMPT):
        raise Halt(line_number, "a command outside a session")
    if contained.startswith(HTML_OPENING):
        raise Halt(line_number, "HTML, which the check does not read")


def text_line(line: str, line_number: int) -> str:
    """Returns a line of text outside the fenced blocks; fails on one whose text, its containers set
    aside, begins a fence, a command or HTML, as on one with a cell of a table row that does."""
    for cell in CELL_SEPARATOR.split(line):
        require_no_command(cell, line_number)
    return line


def fenced_blocks_in(readme: str, root: Path) -> list[FencedBlock]:
    """Returns the fenced blocks of a README, whose links name recorded cases under root."""
    lines = iter(enumerate(readme.splitlines(), start=1))
    context = Context(section="", case=None, paragraph=(), last_paragraph=())
    fenced_blocks = []
    for line_number, line in lines:
        if not line.startswith(FENCE):
            context = context.after(text_line(line, line_number), line_number, root)
            continue
        fenced_blocks.append(
            FencedBlock(
                line_number=line_number,
                language=line.removeprefix(FENCE).strip(),
                lines=block_lines(lines, line_number),
                label=context.label(),
                section=context.section,
                case=context.case,
            )
        )
        context = context._replace(paragraph=(), last_paragraph=())
    return fenced_blocks


def text_of(fenced: FencedBlock) -> str:
    """Returns the text of a fenced block's lines, each ending with a newline."""
    return "".join(f"{line}\n" for line in fenced.lines)


def commands_in(fenced: FencedBlock) -> tuple[Command, ...]:
    """Returns the commands of a console block, each with the lines shown after it."""
    starts = [index for index, line in enumerate(fenced.lines) if line.startswith(PROMPT)]
    if starts[:1] != [0]:
        raise Halt(fenced.line_number, "the session does not begin with a command")
    return tuple(
        Command(
            line_number=fenced.line_number + 1 + start,
            typed=fenced.lines[start].removeprefix(PROMPT),
            shown="".join(f"{line}\n" for line in fenced.lines[start + 1 : end]),
        )
        for start, end in zip(starts, [*starts[1:], len(fenced.lines)], strict=True)
    )


def case_listing(fenced: FencedBlock, name: str) -> CaseListing:
    """Returns the listing of a file of the recorded case named last before its block."""
    if fenced.case is None:
        raise Halt(fenced.line_number, f"a listing of {name} before any recorded case")
    return CaseListing(fenced.line_number, fenced.case / name, text_of(fenced))


def consumer_listing(fenced: FencedBlock, name: str) -> ConsumerListing:
    """Returns the listing of a file of the consumer."""
    return ConsumerListing(fenced.line_number, name, text_of(fenced))


def require_commands_in_sessions(fenced: FencedBlock) -> None:
    """Fails on a command, a line typed after the prompt, in a block other than a session's."""
    if fenced.language == SESSION_LANGUAGE:
        return
    commands = [index for index, line in enumerate(fenced.lines) if line.startswith(PROMPT)]
    if commands:
        raise Halt(fenced.line_number + 1 + commands[0], "a command outside a session")


def build_of(fenced: FencedBlock) -> ConsumerBuild:
    """Returns the consumer's build that a fenced block gives, a command for each line that is not
    blank."""
    return ConsumerBuild(
        tuple(
            BuildCommand(fenced.line_number + offset, line)
            for offset, line in enumerate(fenced.lines, start=1)
            if line.strip()
        )
    )


def block_of(fenced: FencedBlock) -> Block:
    """Returns the block that a fenced block is: a listing, a session, the consumer's build, the
    install block or a shown block; fails on a fenced block of any other kind."""
    require_commands_in_sessions(fenced)
    kind = (fenced.section, fenced.language)
    if fenced.label is not None:
        listing = consumer_listing if fenced.section == LIBRARY_SECTION else case_listing
        return listing(fenced, fenced.label)
    if fenced.language == SESSION_LANGUAGE:
        return Session(commands_in(fenced), fenced.case)
    if kind == (LIBRARY_SECTION, SHELL_LANGUAGE):
        return build_of(fenced)
    if kind == (INSTALL_SECTION, SHELL_LANGUAGE):
        return InstallBlock(fenced.line_number, fenced.lines)
    if kind in SHOWN_BLOCKS:
        return ShownBlock(fenced.line_number)
    explanation = f'the check reads no "{fenced.language}" block in "{fenced.section}"'
    raise Halt(fenced.line_number, explanation)


def require_install_block(classified: Sequence[tuple[FencedBlock, Block]]) -> None:
    """Fails on a README that shows no install block."""
    if not any(isinstance(block, InstallBlock) for _fenced, block in classified):
        raise Halt(None, f'the section "{INSTALL_SECTION}" shows no install block')


def require_consumer(classified: Sequence[tuple[FencedBlock, Block]]) -> None:
    """Fails on a README whose library section does not list, build and run the consumer."""
    shown = {type(block) for fenced, block in classified if fenced.section == LIBRARY_SECTION}
    if not {ConsumerListing, ConsumerBuild, Session} <= shown:
        raise Halt(
            None, f'the section "{LIBRARY_SECTION}" does not list, build and run the consumer'
        )


class Findings(NamedTuple):
    """What running a README's examples found: how many examples ran to their end, before the halt
    if the check halted, and none if it halted before it ran one; each difference found; and the
    halt, if there was one."""

    example_count: int
    differences: list[Difference]
    halt: Halt | None


def readme_blocks(readme: Path) -> list[Block]:
    """Returns the blocks of a README, in order; halts on README text that the check cannot read,
    and on a README without an install block or a consumer that its library section lists, builds
    and runs."""
    root = readme.parent.absolute()
    fenced_blocks = fenced_blocks_in(readme_text(readme.read_bytes()), root)
    classified = [(fenced, block_of(fenced)) for fenced in fenced_blocks]
    require_install_block(classified)
    require_consumer(classified)
    return [block for _fenced, block in classified]


def run_readme(readme: Path, programs: Mapping[str, Path]) -> Findings:
    """Runs every example of a README in a fresh workspace, with the executables of the programs
    that its commands name, until the check halts, if it does."""
    example_count = 0
    differences: list[Difference] = []
    try:
        blocks = readme_blocks(readme)
        with tempfile.TemporaryDirectory(prefix="readme-examples-") as directory:
            workspace = Workspace(Path(directory), programs)
            root = readme.parent.absolute()
            (workspace.directory / SOURCE_TREE).symlink_to(root, target_is_directory=True)
            for block in blocks:
                for difference in block.run(workspace):
                    example_count += 1
                    if difference is not None:
                        differences.append(difference)
    except Halt as halt:
        return Findings(example_count, differences, halt)
    return Findings(example_count, differences, None)


def main(arguments: Sequence[str]) -> int:
    """Runs every example of a README, printing each difference, and fails if there is one."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--readme", type=Path, required=True, help="the README")
    parser.add_argument("--mkatoms", type=Path, required=True, help="the mkatoms its commands run")
    parser.add_argument("--cmake", type=Path, required=True, help="the CMake that its build runs")
    options = parser.parse_args(arguments)
    readme: Path = options.readme
    programs = {"mkatoms": options.mkatoms.absolute(), "cmake": options.cmake.absolute()}
    findings = run_readme(readme, programs)
    for difference in findings.differences:
        print(f"{readme.name}:{difference.line_number}: {difference.explanation}", file=sys.stderr)
    if findings.halt is not None:
        line_number = findings.halt.line_number
        located = "" if line_number is None else f"{line_number}:"
        print(f"{readme.name}:{located} {findings.halt.reason}", file=sys.stderr)
    if findings.differences or findings.halt is not None:
        return 1
    print(f"{readme.name}: {findings.example_count} examples as shown")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
