"""Tests of readme_examples.py, on small READMEs, recorded cases and programs."""

from pathlib import Path

import pytest
import readme_examples

# A CMake that builds the consumer as a program that writes nothing.
SILENT_BUILD = (
    "mkdir -p build && printf '#!/bin/sh\\n' > build/consumer && chmod +x build/consumer\n"
)

# A plain build that runs the commands of INSTALL, with its own build directory, prefix and
# parallel jobs.
PLAIN_BUILD = """#!/bin/sh
(cd "$source" && plainly "$cmake" -B "$scratch/build")
plainly "$cmake" --build "$scratch/build" --parallel 8
plainly "$cmake" --install "$scratch/build" --prefix "$scratch/prefix" > "$scratch/install.log"
"""

# An installation section whose install block gives the commands that PLAIN_BUILD runs.
INSTALL = """
## Installation

```sh
cmake -B build
cmake --build build
cmake --install build
```
"""

# A library section that lists, builds and runs a consumer, which writes nothing.
LIBRARY = """
## Use as a library

`CMakeLists.txt`:

```cmake
project(consumer)
```

```sh
cmake -B build
```

```console
$ build/consumer
```
"""

# The sections that every README needs: an install block, and a consumer.
CONSUMER = INSTALL + LIBRARY


def program(path: Path, script: str) -> Path:
    """Writes a shell script that runs a script, as an executable file, and returns its path."""
    path.write_text("#!/bin/sh\n" + script)
    path.chmod(0o755)
    return path


def check(
    tmp_path: Path,
    readme: str | bytes,
    mkatoms: str = "cat\n",
    cmake: str = SILENT_BUILD,
    plain_build: str | None = PLAIN_BUILD,
) -> int:
    """Runs readme_examples.py on a README in tmp_path, beside a plain build, if one is given, with
    programs that run the given scripts as mkatoms and as CMake."""
    if isinstance(readme, bytes):
        (tmp_path / "README.md").write_bytes(readme)
    else:
        (tmp_path / "README.md").write_text(readme)
    if plain_build is not None:
        (tmp_path / "tools").mkdir(exist_ok=True)
        (tmp_path / "tools" / "plain-build.sh").write_text(plain_build)
    return readme_examples.main(
        [
            "--readme",
            str(tmp_path / "README.md"),
            "--mkatoms",
            str(program(tmp_path / "mkatoms-program", mkatoms)),
            "--cmake",
            str(program(tmp_path / "cmake-program", cmake)),
        ]
    )


def record_case(
    tmp_path: Path, name: str, command: str, transcript: str, files: dict[str, str] | None = None
) -> None:
    """Records a case under tests/transcripts: the solver command, its transcript and other
    files."""
    case = tmp_path / "tests" / "transcripts" / name
    case.mkdir(parents=True)
    (case / "command").write_text(command + "\n")
    (case / "output.txt").write_text(transcript)
    for file_name, text in (files or {}).items():
        (case / file_name).write_text(text)


def session(*lines: str) -> str:
    """Returns a console block of lines."""
    return "```console\n" + "".join(f"{line}\n" for line in lines) + "```\n"


def case_link(name: str) -> str:
    """Returns a paragraph that links to a recorded case."""
    return f"[`{name}`](tests/transcripts/{name}):\n\n"


def test_a_command_that_writes_what_the_readme_shows_passes(tmp_path: Path) -> None:
    readme = session("$ mkatoms --version", "mkatoms 3.0.0") + CONSUMER
    assert check(tmp_path, readme, mkatoms="echo 'mkatoms 3.0.0'\n") == 0


def test_a_command_that_writes_otherwise_fails(tmp_path: Path) -> None:
    readme = session("$ mkatoms --version", "mkatoms 3.0.0") + CONSUMER
    assert check(tmp_path, readme, mkatoms="echo 'mkatoms 2.20'\n") == 1


def test_a_command_that_writes_more_than_is_shown_fails(tmp_path: Path) -> None:
    readme = session("$ mkatoms --version") + CONSUMER
    assert check(tmp_path, readme, mkatoms="echo 'mkatoms 3.0.0'\n") == 1


def test_a_difference_is_reported_at_the_line_of_its_command(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    readme = "Its version:\n\n" + session("$ mkatoms --version", "mkatoms 3.0.0") + CONSUMER
    check(tmp_path, readme, mkatoms="echo 'mkatoms 2.20'\n")
    assert capsys.readouterr().err.startswith("README.md:4: mkatoms --version\n")


def test_a_pipeline_reads_the_transcript_of_its_recorded_case(tmp_path: Path) -> None:
    record_case(tmp_path, "clingo/opt", "clingo program.lp", "Answer: 1\nin(1)\n")
    readme = (
        case_link("clingo/opt")
        + session("$ clingo program.lp | mkatoms", "Answer: 1", "in(1)")
        + CONSUMER
    )
    assert check(tmp_path, readme) == 0


def test_a_pipeline_reads_the_recorded_case_named_last_before_its_session(tmp_path: Path) -> None:
    record_case(tmp_path, "clingo/first", "clingo program.lp", "first\n")
    record_case(tmp_path, "clingo/second", "clingo program.lp", "second\n")
    readme = (
        case_link("clingo/first")
        + case_link("clingo/second")
        + session("$ clingo program.lp | mkatoms", "second")
        + CONSUMER
    )
    assert check(tmp_path, readme) == 0


def test_a_pipelines_solver_command_is_what_comes_before_its_last_pipe(tmp_path: Path) -> None:
    record_case(tmp_path, "wasp/opt", "gringo -o smodels program.lp | wasp", "{in(1)}\n")
    readme = (
        case_link("wasp/opt")
        + session("$ gringo -o smodels program.lp | wasp | mkatoms", "{in(1)}")
        + CONSUMER
    )
    assert check(tmp_path, readme) == 0


def test_a_pipeline_whose_solver_command_its_recorded_case_does_not_record_fails(
    tmp_path: Path,
) -> None:
    record_case(tmp_path, "clingo/opt", "clingo program.lp", "in(1)\n")
    readme = (
        case_link("clingo/opt") + session("$ clingo -n 0 program.lp | mkatoms", "in(1)") + CONSUMER
    )
    assert check(tmp_path, readme) == 1


def test_a_pipeline_before_any_recorded_case_is_named_fails(tmp_path: Path) -> None:
    readme = session("$ clingo program.lp | mkatoms") + CONSUMER
    assert check(tmp_path, readme) == 1


def test_a_pipeline_on_a_recorded_case_without_a_command_fails(tmp_path: Path) -> None:
    case = tmp_path / "tests" / "transcripts" / "synthetic" / "crlf"
    case.mkdir(parents=True)
    (case / "output.txt").write_text("in(1)\n")
    readme = case_link("synthetic/crlf") + session("$ clingo program.lp | mkatoms") + CONSUMER
    assert check(tmp_path, readme) == 1


def test_a_link_to_a_recorded_case_without_a_transcript_fails(tmp_path: Path) -> None:
    record_case(tmp_path, "clingo/opt", "clingo program.lp", "")
    (tmp_path / "tests" / "transcripts" / "clingo" / "opt" / "output.txt").unlink()
    readme = case_link("clingo/opt") + CONSUMER
    assert check(tmp_path, readme) == 1


def test_a_command_without_a_pipe_reads_no_input(tmp_path: Path) -> None:
    record_case(tmp_path, "clingo/opt", "clingo program.lp", "in(1)\n")
    readme = case_link("clingo/opt") + session("$ mkatoms") + CONSUMER
    assert check(tmp_path, readme) == 0


def test_a_command_is_given_its_arguments_as_typed(tmp_path: Path) -> None:
    readme = session("$ mkatoms -ma --solver 'dlv 2'", "-ma", "--solver", "dlv 2") + CONSUMER
    assert check(tmp_path, readme, mkatoms="printf '%s\\n' \"$@\"\n") == 0


def test_what_a_command_writes_to_standard_error_is_shown_in_turn_with_its_output(
    tmp_path: Path,
) -> None:
    readme = session("$ mkatoms", "out", "err", "out again") + CONSUMER
    script = "echo out\necho err >&2\necho 'out again'\n"
    assert check(tmp_path, readme, mkatoms=script) == 0


def test_echo_exit_status_writes_the_exit_status_of_the_command_before_it(tmp_path: Path) -> None:
    readme = session("$ mkatoms", "$ echo $?", "3") + CONSUMER
    assert check(tmp_path, readme, mkatoms="exit 3\n") == 0


def test_echo_exit_status_before_any_command_fails(tmp_path: Path) -> None:
    readme = session("$ echo $?", "0") + CONSUMER
    assert check(tmp_path, readme) == 1


def test_a_command_of_a_program_the_check_does_not_know_fails(tmp_path: Path) -> None:
    readme = session("$ true") + CONSUMER
    assert check(tmp_path, readme) == 1


def test_a_command_that_names_no_program_fails(tmp_path: Path) -> None:
    readme = session("$ ") + CONSUMER
    assert check(tmp_path, readme) == 1


def test_a_command_with_an_unclosed_quote_fails(tmp_path: Path) -> None:
    readme = session("$ mkatoms --solver 'dlv") + CONSUMER
    assert check(tmp_path, readme, mkatoms="true\n") == 1


def test_a_program_that_does_not_exist_writes_its_name_and_why(tmp_path: Path) -> None:
    readme = session("$ build/missing", "build/missing: No such file or directory") + CONSUMER
    assert check(tmp_path, readme) == 0


def test_a_program_that_does_not_exist_exits_127(tmp_path: Path) -> None:
    readme = (
        session("$ build/missing", "build/missing: No such file or directory", "$ echo $?", "127")
        + CONSUMER
    )
    assert check(tmp_path, readme) == 0


def test_a_session_that_does_not_begin_with_a_command_fails(tmp_path: Path) -> None:
    readme = session("in(1)", "$ mkatoms") + CONSUMER
    assert check(tmp_path, readme) == 1


def test_a_command_runs_without_the_environment_of_the_check(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    monkeypatch.setenv("MKATOMS_PROBE", "set")
    readme = session("$ mkatoms", "unset") + CONSUMER
    assert check(tmp_path, readme, mkatoms='echo "${MKATOMS_PROBE-unset}"\n') == 0


def test_a_command_runs_with_the_systems_search_path(tmp_path: Path) -> None:
    readme = session("$ mkatoms", "/usr/bin:/bin") + CONSUMER
    assert check(tmp_path, readme, mkatoms='echo "$PATH"\n') == 0


def test_a_command_runs_with_the_home_directory_of_the_check(tmp_path: Path) -> None:
    readme = session("$ mkatoms", str(Path.home())) + CONSUMER
    assert check(tmp_path, readme, mkatoms='echo "$HOME"\n') == 0


def test_a_listing_that_its_recorded_cases_file_holds_passes(tmp_path: Path) -> None:
    record_case(tmp_path, "clingo/opt", "clingo program.lp", "", {"program.lp": "a.\nb.\n"})
    readme = case_link("clingo/opt") + "`program.lp`:\n\n```clingo\na.\nb.\n```\n" + CONSUMER
    assert check(tmp_path, readme) == 0


def test_a_listing_that_differs_from_its_recorded_cases_file_fails(tmp_path: Path) -> None:
    record_case(tmp_path, "clingo/opt", "clingo program.lp", "", {"program.lp": "a.\nb.\n"})
    readme = case_link("clingo/opt") + "`program.lp`:\n\n```clingo\na.\n```\n" + CONSUMER
    assert check(tmp_path, readme) == 1


def test_a_listing_of_a_file_its_recorded_case_does_not_hold_fails(tmp_path: Path) -> None:
    record_case(tmp_path, "clingo/opt", "clingo program.lp", "")
    readme = case_link("clingo/opt") + "`program.lp`:\n\n```clingo\n```\n" + CONSUMER
    assert check(tmp_path, readme) == 1


def test_a_listing_before_any_recorded_case_is_named_fails(tmp_path: Path) -> None:
    readme = "`program.lp`:\n\n```clingo\n```\n" + CONSUMER
    assert check(tmp_path, readme) == 1


def test_the_consumers_listings_are_written_into_the_workspace(tmp_path: Path) -> None:
    log = tmp_path / "listed.txt"
    check(tmp_path, CONSUMER, cmake=f"{SILENT_BUILD}cat CMakeLists.txt > '{log}'\n")
    assert log.read_text() == "project(consumer)\n"


def test_a_consumers_listing_in_a_subdirectory_is_written_there(tmp_path: Path) -> None:
    log = tmp_path / "listed.txt"
    readme = CONSUMER.replace("`CMakeLists.txt`:", "`src/CMakeLists.txt`:")
    check(tmp_path, readme, cmake=f"{SILENT_BUILD}cat src/CMakeLists.txt > '{log}'\n")
    assert log.read_text() == "project(consumer)\n"


def test_the_workspace_holds_the_source_tree_as_mkatoms(tmp_path: Path) -> None:
    log = tmp_path / "source.txt"
    cmake = f"{SILENT_BUILD}head -n 1 mkatoms/README.md > '{log}'\n"
    check(tmp_path, "# a README\n" + CONSUMER, cmake=cmake)
    assert log.read_text() == "# a README\n"


def test_a_session_runs_its_program_from_the_workspace(tmp_path: Path) -> None:
    readme = CONSUMER.replace("$ build/consumer\n", "$ build/consumer\nbuilt\n")
    build = (
        "mkdir -p build && printf '#!/bin/sh\\necho built\\n' > build/consumer\n"
        "chmod +x build/consumer\n"
    )
    assert check(tmp_path, readme, cmake=build) == 0


def test_a_build_command_that_fails_fails(tmp_path: Path) -> None:
    readme = CONSUMER.replace("$ build/consumer", "$ mkatoms")
    assert check(tmp_path, readme, cmake="exit 1\n") == 1


def test_the_install_block_is_not_run(tmp_path: Path) -> None:
    log = tmp_path / "commands.txt"
    check(tmp_path, CONSUMER, cmake=f"{SILENT_BUILD}echo \"$*\" >> '{log}'\n")
    assert log.read_text() == "-B build\n"


def test_a_readme_without_the_library_section_fails(tmp_path: Path) -> None:
    assert check(tmp_path, session("$ mkatoms")) == 1


def test_a_library_section_that_lists_no_file_of_the_consumer_fails(tmp_path: Path) -> None:
    readme = CONSUMER.replace("`CMakeLists.txt`:\n\n```cmake\nproject(consumer)\n```\n", "")
    assert check(tmp_path, readme) == 1


def test_a_library_section_that_does_not_build_the_consumer_fails(tmp_path: Path) -> None:
    readme = CONSUMER.replace("```sh\ncmake -B build\n```\n", "").replace(
        "$ build/consumer", "$ mkatoms"
    )
    assert check(tmp_path, readme) == 1


def test_a_library_section_that_does_not_run_the_consumer_fails(tmp_path: Path) -> None:
    readme = CONSUMER.replace("```console\n$ build/consumer\n```\n", "")
    assert check(tmp_path, readme) == 1


def test_a_consumers_listing_of_a_file_outside_the_workspace_fails(tmp_path: Path) -> None:
    readme = CONSUMER.replace("`CMakeLists.txt`:", "`../CMakeLists.txt`:")
    assert check(tmp_path, readme) == 1


def test_a_consumers_listing_at_an_absolute_path_fails(tmp_path: Path) -> None:
    readme = CONSUMER.replace("`CMakeLists.txt`:", f"`{tmp_path}/CMakeLists.txt`:")
    assert check(tmp_path, readme) == 1


def test_a_block_that_is_not_closed_fails(tmp_path: Path) -> None:
    assert check(tmp_path, CONSUMER + "```console\n$ mkatoms\n") == 1


def test_the_examples_run_as_shown_are_counted(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    record_case(tmp_path, "clingo/opt", "clingo program.lp", "in(1)\n", {"program.lp": "a.\n"})
    readme = (
        case_link("clingo/opt")
        + "`program.lp`:\n\n```clingo\na.\n```\n\n"
        + session("$ clingo program.lp | mkatoms", "in(1)", "$ echo $?", "0")
        + CONSUMER
    )
    check(tmp_path, readme)
    assert capsys.readouterr().out == "README.md: 7 examples as shown\n"


def test_a_check_that_halts_counts_the_examples_that_ran_before_its_halt(tmp_path: Path) -> None:
    readme = tmp_path / "README.md"
    readme.write_text(session("$ mkatoms --version", "mkatoms 3.0.0", "$ true") + CONSUMER)
    (tmp_path / "tools").mkdir()
    (tmp_path / "tools" / "plain-build.sh").write_text(PLAIN_BUILD)
    programs = {
        "mkatoms": program(tmp_path / "mkatoms-program", "echo 'mkatoms 3.0.0'\n"),
        "cmake": program(tmp_path / "cmake-program", SILENT_BUILD),
    }
    findings = readme_examples.run_readme(readme, programs)
    assert (findings.example_count, findings.halt is not None) == (1, True)


def test_a_check_that_halts_before_it_runs_an_example_counts_none(tmp_path: Path) -> None:
    readme = tmp_path / "README.md"
    readme.write_text(LIBRARY)
    programs = {
        "mkatoms": program(tmp_path / "mkatoms-program", "cat\n"),
        "cmake": program(tmp_path / "cmake-program", SILENT_BUILD),
    }
    findings = readme_examples.run_readme(readme, programs)
    assert (findings.example_count, findings.halt is not None) == (0, True)


def test_an_indented_fence_fails(tmp_path: Path) -> None:
    readme = "- an item\n\n  ```console\n  $ mkatoms --version\n  ```\n" + CONSUMER
    assert check(tmp_path, readme) == 1


def test_a_fence_of_tildes_fails(tmp_path: Path) -> None:
    readme = "~~~console\n$ mkatoms --version\n~~~\n" + CONSUMER
    assert check(tmp_path, readme) == 1


def test_a_block_of_a_kind_that_the_check_does_not_read_fails(tmp_path: Path) -> None:
    readme = "## Notes\n\n```text\nanything\n```\n" + CONSUMER
    assert check(tmp_path, readme) == 1


def test_a_shown_block_is_not_run(tmp_path: Path) -> None:
    log = tmp_path / "invocations.txt"
    readme = "## Development\n\n```sh\nmkatoms --version\n```\n" + CONSUMER
    passed = check(tmp_path, readme, mkatoms=f"echo \"$*\" >> '{log}'\n")
    assert (passed, log.exists()) == (0, False)


def test_a_command_in_a_block_other_than_a_session_fails(tmp_path: Path) -> None:
    readme = "## Development\n\n```sh\n$ mkatoms --version\n```\n" + CONSUMER
    assert check(tmp_path, readme) == 1


def test_a_command_in_the_text_fails(tmp_path: Path) -> None:
    readme = "$ mkatoms --version\n\n" + CONSUMER
    assert check(tmp_path, readme) == 1


def test_a_block_after_a_paragraph_that_names_its_file_among_other_words_fails(
    tmp_path: Path,
) -> None:
    record_case(tmp_path, "clingo/opt", "clingo program.lp", "", {"program.lp": "a.\n"})
    readme = case_link("clingo/opt") + "It solves `program.lp`:\n\n```clingo\nb.\n```\n" + CONSUMER
    assert check(tmp_path, readme) == 1


def test_a_files_name_that_ends_a_longer_paragraph_labels_no_listing(tmp_path: Path) -> None:
    record_case(tmp_path, "clingo/opt", "clingo program.lp", "", {"program.lp": "a.\n"})
    readme = case_link("clingo/opt") + "Its program,\n`program.lp`:\n\n```clingo\na.\n```\n"
    assert check(tmp_path, readme + CONSUMER) == 1


def test_a_labelled_session_in_the_library_section_does_not_run_the_consumer(
    tmp_path: Path,
) -> None:
    readme = CONSUMER.replace("```console\n", "`run.txt`:\n\n```console\n")
    assert check(tmp_path, readme) == 1


def test_a_link_to_a_file_of_a_recorded_case_fails(tmp_path: Path) -> None:
    record_case(tmp_path, "clingo/opt", "clingo program.lp", "", {"program.lp": "a.\n"})
    readme = "[its program](tests/transcripts/clingo/opt/program.lp)\n\n" + CONSUMER
    assert check(tmp_path, readme) == 1


def test_a_link_to_a_recorded_case_by_another_path_fails(tmp_path: Path) -> None:
    record_case(tmp_path, "clingo/opt", "clingo program.lp", "")
    readme = "[the case](./tests/transcripts/clingo/opt)\n\n" + CONSUMER
    assert check(tmp_path, readme) == 1


def test_a_link_to_a_recorded_case_that_does_not_exist_fails(tmp_path: Path) -> None:
    readme = "[the case](tests/transcripts/clingo/missing)\n\n" + CONSUMER
    assert check(tmp_path, readme) == 1


def test_a_link_to_the_recorded_cases_passes(tmp_path: Path) -> None:
    readme = "[the cases](tests/transcripts)\n\n" + CONSUMER
    assert check(tmp_path, readme) == 0


def test_a_titled_link_to_a_recorded_case_fails_at_its_line(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    record_case(tmp_path, "clingo/opt", "clingo program.lp", "in(1)\n")
    readme = '# A README\n\n[the case](tests/transcripts/clingo/opt "optN")\n\n' + CONSUMER
    assert check(tmp_path, readme) == 1
    assert capsys.readouterr().err.startswith("README.md:3: ")


def test_a_reference_style_link_to_a_recorded_case_fails_at_its_definition(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    record_case(tmp_path, "clingo/opt", "clingo program.lp", "in(1)\n")
    readme = "[the case][opt]\n\n[opt]: tests/transcripts/clingo/opt\n\n" + CONSUMER
    assert check(tmp_path, readme) == 1
    assert capsys.readouterr().err.startswith("README.md:3: ")


def test_a_mention_of_the_recorded_cases_outside_a_link_fails(tmp_path: Path) -> None:
    readme = "The cases lie under `tests/transcripts`.\n\n" + CONSUMER
    assert check(tmp_path, readme) == 1


def test_a_link_whose_text_alone_names_the_recorded_cases_fails(tmp_path: Path) -> None:
    readme = "[tests/transcripts](https://example.org/cases)\n\n" + CONSUMER
    assert check(tmp_path, readme) == 1


def test_a_case_linked_in_a_heading_is_the_case_the_next_pipeline_reads(tmp_path: Path) -> None:
    record_case(tmp_path, "clingo/first", "clingo first.lp", "first\n")
    record_case(tmp_path, "clingo/second", "clingo program.lp", "second\n")
    readme = (
        case_link("clingo/first")
        + "## [The second case](tests/transcripts/clingo/second)\n\n"
        + session("$ clingo program.lp | mkatoms", "second")
        + CONSUMER
    )
    assert check(tmp_path, readme) == 0


def halt_line(tmp_path: Path, readme: str, capsys: pytest.CaptureFixture[str]) -> str:
    """Runs the check on a README whose mkatoms prints its version, and returns the start of what it
    writes to standard error, up to its first space: the README's name and the line it halts at."""
    assert check(tmp_path, readme, mkatoms="echo 'mkatoms 3.0.0'\n") == 1
    return capsys.readouterr().err.split(" ", 1)[0]


def test_a_session_in_an_indented_code_block_fails_at_its_line(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    readme = "It prints its version:\n\n    $ mkatoms --version\n    mkatoms 2.20\n\n" + CONSUMER
    assert halt_line(tmp_path, readme, capsys) == "README.md:3:"


def test_a_fenced_session_in_a_block_quote_fails_at_its_line(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    readme = "A note.\n\n> ```console\n> $ mkatoms --version\n> mkatoms 2.20\n> ```\n\n" + CONSUMER
    assert halt_line(tmp_path, readme, capsys) == "README.md:3:"


def test_an_unfenced_session_in_a_block_quote_fails_at_its_line(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    readme = "A note.\n\n> $ mkatoms --version\n> mkatoms 2.20\n\n" + CONSUMER
    assert halt_line(tmp_path, readme, capsys) == "README.md:3:"


def test_a_command_after_a_list_marker_fails_at_its_line(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    readme = "Its version:\n\n1. $ mkatoms --version\n   mkatoms 2.20\n\n" + CONSUMER
    assert halt_line(tmp_path, readme, capsys) == "README.md:3:"


def test_a_fence_opened_after_a_list_marker_fails_at_its_line(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    readme = "Its version:\n\n- ```console\n  $ mkatoms --version\n  ```\n\n" + CONSUMER
    assert halt_line(tmp_path, readme, capsys) == "README.md:3:"


def test_a_command_in_a_table_cell_fails_at_its_line(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    readme = "| runs | prints |\n|---|---|\n| $ mkatoms --version | mkatoms 2.20 |\n\n" + CONSUMER
    assert halt_line(tmp_path, readme, capsys) == "README.md:3:"


def test_a_command_in_a_cell_of_a_row_without_its_outer_pipes_fails_at_its_line(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    readme = "runs | prints\n--- | ---\nmkatoms 3.0.0 | $ mkatoms --version\n\n" + CONSUMER
    assert halt_line(tmp_path, readme, capsys) == "README.md:3:"


def test_html_fails_at_its_line(tmp_path: Path, capsys: pytest.CaptureFixture[str]) -> None:
    readme = "Its version:\n\n<p>$ mkatoms --version</p>\n\n" + CONSUMER
    assert halt_line(tmp_path, readme, capsys) == "README.md:3:"


def test_a_table_whose_cells_hold_no_command_passes(tmp_path: Path) -> None:
    readme = "| runs | prints |\n|---|---|\n| `mkatoms --version` | `a \\| b` |\n\n" + CONSUMER
    assert check(tmp_path, readme) == 0


def test_a_list_whose_items_hold_no_command_passes(tmp_path: Path) -> None:
    readme = "- one item\n  * another, with a dollar: $5\n3) a third\n\n" + CONSUMER
    assert check(tmp_path, readme) == 0


def test_an_install_block_passes_though_the_plain_builds_directory_prefix_and_jobs_differ(
    tmp_path: Path,
) -> None:
    assert check(tmp_path, CONSUMER) == 0


def test_an_install_block_that_differs_from_the_plain_builds_commands_fails(tmp_path: Path) -> None:
    readme = CONSUMER.replace("cmake --build build\n", "cmake --build build --target mkatoms\n")
    assert check(tmp_path, readme) == 1


def test_a_plain_build_whose_commands_differ_from_the_install_block_fails(tmp_path: Path) -> None:
    plain_build = PLAIN_BUILD.replace("--parallel 8", "--parallel 8 --config Debug")
    assert check(tmp_path, CONSUMER, plain_build=plain_build) == 1


def test_a_readme_without_an_install_block_fails(tmp_path: Path) -> None:
    assert check(tmp_path, LIBRARY) == 1


def test_an_install_block_without_a_plain_build_fails(tmp_path: Path) -> None:
    assert check(tmp_path, CONSUMER, plain_build=None) == 1


def test_a_consumers_listing_in_the_source_trees_link_fails(tmp_path: Path) -> None:
    readme = CONSUMER.replace("`CMakeLists.txt`:", "`mkatoms/README.md`:")
    assert check(tmp_path, readme) == 1


def test_a_consumers_listing_in_the_source_trees_link_leaves_the_source_tree_as_it_was(
    tmp_path: Path,
) -> None:
    readme = CONSUMER.replace("`CMakeLists.txt`:", "`mkatoms/README.md`:")
    check(tmp_path, readme)
    assert (tmp_path / "README.md").read_text() == readme


def test_a_program_outside_the_workspace_fails(tmp_path: Path) -> None:
    readme = session("$ ../program", "../program: No such file or directory") + CONSUMER
    assert check(tmp_path, readme) == 1


def test_a_program_through_the_source_trees_link_fails(tmp_path: Path) -> None:
    readme = session("$ mkatoms/mkatoms-program") + CONSUMER
    assert check(tmp_path, readme) == 1


def test_a_program_at_an_absolute_path_fails(tmp_path: Path) -> None:
    readme = session("$ /bin/echo shown", "shown") + CONSUMER
    assert check(tmp_path, readme) == 1


def test_a_command_that_runs_past_its_time_fails(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    monkeypatch.setattr(readme_examples, "COMMAND_SECONDS", 0.5)
    readme = session("$ mkatoms") + CONSUMER
    assert check(tmp_path, readme, mkatoms="exec sleep 30\n") == 1


def test_a_command_whose_output_is_not_utf_8_fails_at_its_line(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    readme = session("$ mkatoms", "shown") + CONSUMER
    check(tmp_path, readme, mkatoms="printf '\\377\\n'\n")
    assert capsys.readouterr().err == "README.md:2: mkatoms writes text that is not UTF-8\n"


def test_a_readme_that_is_not_utf_8_fails_at_its_line(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    check(tmp_path, b"# A README\n\xff\n" + CONSUMER.encode())
    assert capsys.readouterr().err == "README.md:2: the line is not UTF-8\n"


def test_a_listing_of_a_recorded_cases_file_that_is_not_utf_8_fails(tmp_path: Path) -> None:
    record_case(tmp_path, "clingo/opt", "clingo program.lp", "")
    (tmp_path / "tests" / "transcripts" / "clingo" / "opt" / "program.lp").write_bytes(b"\xff\n")
    readme = case_link("clingo/opt") + "`program.lp`:\n\n```clingo\na.\n```\n" + CONSUMER
    assert check(tmp_path, readme) == 1


def test_a_pipeline_whose_recorded_command_is_not_utf_8_fails(tmp_path: Path) -> None:
    record_case(tmp_path, "clingo/opt", "clingo program.lp", "in(1)\n")
    (tmp_path / "tests" / "transcripts" / "clingo" / "opt" / "command").write_bytes(b"\xff\n")
    readme = case_link("clingo/opt") + session("$ clingo program.lp | mkatoms", "in(1)") + CONSUMER
    assert check(tmp_path, readme) == 1


def test_the_differences_of_a_session_before_an_unrunnable_command_are_reported(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    readme = session("$ mkatoms --version", "mkatoms 3.0.0", "$ true") + CONSUMER
    check(tmp_path, readme, mkatoms="echo 'mkatoms 2.20'\n")
    assert capsys.readouterr().err.startswith("README.md:2: mkatoms --version\n")


def test_the_differences_of_earlier_examples_are_reported_with_an_unrunnable_one(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    readme = session("$ mkatoms --version", "mkatoms 3.0.0") + session("$ true") + CONSUMER
    check(tmp_path, readme, mkatoms="echo 'mkatoms 2.20'\n")
    assert capsys.readouterr().err.startswith("README.md:2: mkatoms --version\n")


# A library section whose consumer holds a file, tool, that cannot be executed.
LIBRARY_WITH_A_TOOL = CONSUMER.replace(
    "```console\n", "`tool`:\n\n```text\nanything\n```\n\n```console\n"
)


def test_a_program_that_cannot_be_executed_writes_its_name_that_it_cannot_and_why(
    tmp_path: Path,
) -> None:
    readme = LIBRARY_WITH_A_TOOL.replace(
        "$ build/consumer\n",
        "$ build/consumer\n$ ./tool\n./tool: cannot be executed: Permission denied\n",
    )
    assert check(tmp_path, readme) == 0


def test_a_program_that_cannot_be_executed_exits_126(tmp_path: Path) -> None:
    readme = LIBRARY_WITH_A_TOOL.replace(
        "$ build/consumer\n",
        "$ build/consumer\n$ ./tool\n./tool: cannot be executed: Permission denied\n"
        "$ echo $?\n126\n",
    )
    assert check(tmp_path, readme) == 0


# A CMake that also builds, as build/tool, a script whose interpreter does not exist.
BUILD_WITH_A_MISSING_INTERPRETER = (
    SILENT_BUILD + "printf '#!/nonexistent/interpreter\\n' > build/tool && chmod +x build/tool\n"
)


def test_a_script_whose_interpreter_is_missing_cannot_be_executed_and_exits_126(
    tmp_path: Path,
) -> None:
    readme = CONSUMER.replace(
        "$ build/consumer\n",
        "$ build/consumer\n$ build/tool\n"
        "build/tool: cannot be executed: No such file or directory\n$ echo $?\n126\n",
    )
    assert check(tmp_path, readme, cmake=BUILD_WITH_A_MISSING_INTERPRETER) == 0
