# Contributing to mkatoms

Start with the examples in the [README](README.md), then the design of record,
[`docs/design/mkatoms.md`](docs/design/mkatoms.md), and the registry of names,
[`docs/vocabulary.md`](docs/vocabulary.md). This file is the standard the work is held to.

mkatoms is a filter for the output of answer-set solvers, and only that: it reads a solver's
transcript, writes the answer sets that its selection keeps as a view writes them, and states
through its exit status what the run established. It never runs a solver. It is a library first;
the `mkatoms` command is a thin shell over it that maps arguments, streams and exit statuses. The
MIT licence names Gregory Gelfond.

## Design from the filter's questions

Public operations speak in the domain's terms: transcripts and their lines, classifiers and events,
entries, assignments, costs and answer sets, the candidate, the selection, the conclusion, the views
and the refusals. Spelling lives in the classifiers and meaning in the assembler. A new solver that
prints a known protocol is one enumerator and one row of the solver table; a new protocol is one
more classifier; the assembler, the views and the command line do not change.

What cannot be answered is refused, never guessed: a line outside the solver's protocol, or the
output of a mode that does not transcribe answer sets, is a typed refusal with its line, its kind
and an excerpt. A plausible but wrong answer is the worst defect there is, so the exit status says
whether to trust what was written, and "no models found" is written only for a run that concluded.

## Make represented knowledge inspectable

A distinction the domain draws is drawn in the types: an enumeration where a value names a case,
never a boolean; `std::optional`, an empty range or a distinct enumerator for absence, never a
sentinel; a validated type that makes an invalid state unrepresentable. Failures are values, as
`std::expected`. One concept has one name, and [`docs/vocabulary.md`](docs/vocabulary.md) is the
registry: a change that brings in a concept registers its name in the same change, and two words
for one thing is the same defect as one word for two.

The code is declarative where it can be: `std::ranges` algorithms and views, `std::ranges::to`, and
the monadic operations of `std::optional` and `std::expected`, over raw loops and flags. A raw loop
represents evolving state, an effect, or an early exit whose control flow is the point, and its
state has a name. No walk over input recurses to a depth that the input controls, and no path over
unbounded input is quadratic.

A comment states what its function or type does, in one plain line: never how or why, and never a
reference to a design document. A `NOLINT` carries its reason on the same line, and only after a
better model has been looked for; the compiler is never silenced.

Documentation is held to the same standard as code: it must be intelligible without access to
private working records, and it can never lie. Keep development notes, session logs, per-person
tooling and machine-local paths out of the tree. The README check runs every example of the README.
It fails on one that writes other than the README shows; on a command, a fence or HTML that begins a
line outside the fenced blocks, or a cell of a table row, once indentation, block quotes and list
markers are set aside; and on a mention of the recorded cases other than a link to them or to one of
them.

## Build

A **plain build**, `cmake -B build`, `cmake --build build` and `cmake --install build`, needs CMake
3.23 or later and a C++23 compiler, and nothing else. It uses the compiler's default warnings,
fetches nothing, and installs the command alone.

The **development builds** are what every preset of `CMakePresets.json` makes: each sets
`MKATOMS_DEVELOPMENT`, which switches on the warnings, all fatal, that `cmake/warnings.cmake` names:
every one of clang's but the exclusions it gives with their reasons, and a set of g++'s. It also
switches on the g++ 16.2 check, and the tests, the benchmarks, the fuzz target and mkatoms 2.20,
with their downloads. Catch2 3.16.1, RapidCheck and Google Benchmark 1.10.0 are fetched from pinned
URLs, checked by SHA-256, and built in each preset against its own standard library. The presets are
`clang-libcxx-debug`, `-release`, `-asan`, `-coverage`, `-fuzz` and `-mutation`, and
`gcc-libstdcxx-debug`, `-release` and `-asan`.

The toolchains are clang 23.1.6 with libc++ 23.1.6 and g++ 16.2 with libstdc++. pixi provides
clang, and on Linux x86_64 g++ as well, with CMake 4.5, Ninja, the LLVM tools, Python and the
analysis tools, pinned by `pixi.toml` and `pixi.lock`. On macOS, the g++ presets build with
Homebrew's `g++-16` (package `gcc`), and the mutation preset with Homebrew's clang 23.1 (package
`llvm`), whose LLVM Mull's compiler plugin links.

The code relies on these features of C++23, each implemented by both libc++ 23.1.6 and libstdc++
16.2:

- `std::expected` and `std::unexpected`, with their monadic operations `and_then`, `transform`,
  `or_else` and `transform_error`;
- the monadic operations of `std::optional`;
- `std::ranges::to`, `std::views::join_with` and `std::ranges::fold_left`;
- `std::basic_string::resize_and_overwrite`;
- `std::unreachable` and `std::to_underlying`;
- a lambda with a trailing return type and no parameter list;
- in the tests and benchmarks, `std::views::zip`, `std::views::enumerate`, `std::views::repeat`,
  `std::views::chunk_by` and `std::basic_string::contains`.

## Verification

Every change is held to the gate, green, before it lands. Work is test-first: each behaviour starts
as a failing test, seen to fail for the expected reason, then the smallest change that passes it,
then refactoring with the behaviour pinned. A test name states one proposition, in plain words; a
test that would pass against a null implementation argues nothing.

The single entry point is `pixi run gate` (`tools/gate.sh`). It runs these members in order, the
cheap ones first, stops at the first that fails, and its exit status is the verdict:

| member | what it holds |
|---|---|
| `fetch-mull` | on macOS arm64, first: Mull 0.39.1's runner and its plugin for LLVM 23, each checked by SHA-256 |
| `format-check` | the format check: clang-format's layout, on every C++ file |
| `dup` | the duplication check: no block of 40 tokens or more, about five lines, found more than once by PMD's copy-paste detector |
| `lint-py` | the tools' Python, under ruff's lint and its formatting |
| `type-py` | the tools' Python, under `mypy --strict` |
| `test-py` | the tools' tests |
| `tidy` | clang-tidy, with every warning an error |
| `test-clang` | the suite, under clang with libc++ |
| `test-gcc` | the suite, under g++ with libstdc++ |
| `test-asan` | the suite under AddressSanitizer and UndefinedBehaviorSanitizer, with clang, leaks detected |
| `test-gcc-asan` | the suite under AddressSanitizer and UndefinedBehaviorSanitizer, with g++ |
| `plain-build` | the plain build, with the system compiler, installed and run on every recorded case |
| `readme-examples` | the README check: every example of the README, the library consumer included |
| `fuzz-seeds` | the seed run: the fuzz target, once on each of its seeds |
| `coverage` | the coverage run, held to the coverage floors |
| `crap` | the CRAP scores: below 10 for every function outside the tests |
| `warnings` | the warnings check: every preset that the machine offers, built from an empty build directory, without a line that warns |
| `mutate` | on macOS arm64, last, the mutation run: the mutants that no test kills are the listed equivalent mutants |

The numbers are these:

- **Coverage.** llvm-cov measures lines and branches, and the floors are 98% of lines and of
  branches in total, and 93% of lines and 91% of branches in every file; a file without branches
  reaches any floor of branches. Each floor is the measured figure rounded down, raised
  deliberately and never lowered.
- **CRAP.** A function's complexity squared, times the cube of the fraction of its lines that did
  not run, plus its complexity, from lizard's modified cyclomatic complexity and llvm-cov's
  coverage. Every function outside the tests scores below 10, the benchmarks and the fuzz target
  included.
- **Duplication.** No block of 40 tokens or more is found more than once in `src`, `include`,
  `app`, `bench` or `fuzz`.
- **Mutation.** Every mutant that Mull makes in the library and the command is killed by a test,
  or its code is deleted, or it is an equivalent mutant, listed in
  [`tests/mutation-equivalents.txt`](tests/mutation-equivalents.txt) by its file, line, column and
  mutator, with why no test can kill it.
- **Sanitizers.** The whole suite runs under AddressSanitizer and UndefinedBehaviorSanitizer on both
  toolchains, and stops at the first report. Leaks are detected under clang; g++ 16's
  LeakSanitizer hangs on macOS arm64, so the g++ suite runs without it.
- **Fuzzing.** `pixi run fuzz` fuzzes the streaming entry point with libFuzzer for five minutes,
  under both sanitizers, from seeds made of every recorded transcript, and checks each input for
  leaks. The obligation is totality: an answer for every input, with no crash, hang or unbounded
  allocation.
- **Both standard libraries.** The suite, and its sanitizer runs, pass under clang with libc++ and
  under g++ with libstdc++.
- **No warning.** clang enables every warning but the exclusions that `cmake/warnings.cmake` names
  with their reasons, g++ the set of warnings that it lists, and both compilers and the linker make
  their warnings fatal. The configure, compile and link output of every preset, built from clean,
  holds no line that warns: not from the compiler, the linker or CMake. A fetched library enters as
  a system include; one that still warned would get `-w` on its own target alone, with its reason,
  and never on this code.

The suite holds the recorded cases under [`tests/transcripts`](tests/transcripts), what each solver
printed and what mkatoms writes from it under each selection, and compares mkatoms with mkatoms
2.20, built from the archive, wherever 2.20 reads a run right. Outside the gate, the benchmarks
(`pixi run bench`) measure each stage and end-to-end runs against 2.20 on both toolchains; no claim
about performance stands without a measurement behind it.

**Proposing a change.** Branch off `main`, and land by pull request. Hosted CI does not run the
gate, since GitHub Actions are limited, so the local gate is the verification of record: run
`pixi run gate` before you push, and say in the pull request what it ran. A commit's subject is
plain and imperative ("Make the empty argument vector const", not "fix:"), its body gives the
why, and it names no tool that helped write it.

## Repository presentation

The GitHub description, topics, badges and release metadata state what is true and no more. Badges
are static and honest: the licence, the C++ standard, and a coverage figure that the gate's floor
holds. There is no CI badge, since a CI badge must identify an active workflow. A release tag
corresponds to what was released.
