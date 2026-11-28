# mkatoms

[![License: MIT](https://img.shields.io/badge/license-MIT-blue?style=flat-square)](LICENSE)
![C++23](https://img.shields.io/badge/C%2B%2B-23-blue?style=flat-square)
[![Coverage 98%](https://img.shields.io/badge/coverage-98%25-brightgreen?style=flat-square)](CONTRIBUTING.md#verification)

mkatoms is a filter for the output of answer-set solvers, and only that: it reads what a solver
prints on standard input, and writes the solver's answer sets, each entry, an atom or a shown term,
on a line of its own, and a marker after each answer set. It never runs a solver.

This is mkatoms 3.0.0, a new implementation of Marcello Balduccini's mkatoms in C++23, under the
MIT licence. It keeps the options of his 2.20, `-a`, `-m`, `-n` and `-x`, and reads clingo,
clingcon, zetesis, DLV 2 and WASP. For each of them, and for each optimisation mode it reads, it
writes the optimal answer sets, each once. Its exit status says whether the solver reached a
conclusion, so a run that proved nothing is never mistaken for one that did.

**Highlights**

- **One selection of optima for every solver.** Each solver reports optimisation in its own way;
  mkatoms reads each solver's lines into the same events, and one assembler selects the optimal
  answer sets for all of them.
- **Refuses rather than guesses.** Output of a solver mode that does not transcribe answer sets,
  such as brave or cautious consequences, is refused with the line, what was refused and an
  excerpt. So is an unrecognised line within the solver's protocol region.
- **Says what a run established.** A run whose search was cut short, whose optimum was not
  proven, or whose input ends inside an answer set exits 1, and its diagnostic names what it
  lacks; "no models found" is written only for a run that concluded.
- **No fixed limits.** A line of any length is read, in one pass, and memory does not grow with
  the number of answer sets: at most one candidate for the optimum is held.
- **A library first.** The command maps arguments, streams and exit statuses onto a library that
  holds every capability.

## A first example

The examples here need no solver. Each reads the transcript of a recorded case under
[`tests/transcripts`](tests/transcripts): a program, the solver command that solved it, and what
the solver printed. The recorded case
[`tests/transcripts/clingo/first-model`](tests/transcripts/clingo/first-model) solves

`program.lp`:

```clingo
a :- not b.
b :- not a.
c :- a.
c :- b.
s("x y").
neg(-3).
f(g(1),"q\"z").
-d.
```

with `clingo program.lp`, which printed

`output.txt`:

```text
clingo version 5.8.2
Reading from program.lp
Solving...
Answer: 1 (Time: 0.000s)
s("x y") f(g(1),"q\"z") neg(-3) -d b c
SATISFIABLE

Models       : 1+
Calls        : 1
Time         : 0.000s (Solving: 0.00s 1st Model: 0.00s Unsat: 0.00s)
CPU Time     : 0.000s
```

mkatoms writes the answer set, each entry as the solver printed it on a line of its own, then the
marker `::endmodel`, and drops the rest:

```console
$ clingo program.lp | mkatoms
s("x y")
f(g(1),"q\"z")
neg(-3)
-d
b
c
::endmodel
```

A string keeps its spaces and escaped quotes, and `-d`, strongly negated, stays as printed.

## Facts and the meta-model

`-a` writes each atom as a fact, and the marker `%%endmodel`. `-m` writes each entry E of the K-th
answer set as `holds_in(E,K)`, K counting from 1, and no marker unless `-a` is given too; with `-a`,
a strongly negated atom `-p` is written `neg(p)`. On the same recorded case,
[`tests/transcripts/clingo/first-model`](tests/transcripts/clingo/first-model):

```console
$ clingo program.lp | mkatoms -a
s("x y").
f(g(1),"q\"z").
neg(-3).
-d.
b.
c.
%%endmodel
$ clingo program.lp | mkatoms -ma
holds_in(s("x y"),1).
holds_in(f(g(1),"q\"z"),1).
holds_in(neg(-3),1).
holds_in(neg(d),1).
holds_in(b,1).
holds_in(c,1).
%%endmodel
```

Here `neg(-3)` is an atom of the program, not a rewriting; a negative integer is never rewritten.
A shown term, such as the integer that `#show 3.` adds, is not an atom, so `-a` alone refuses it,
while `-m` writes it as `holds_in(3,K)`.

## Optimal answer sets

In an optimisation, a solver reports answer sets that later ones improve on, and some solvers
report an optimum more than once. mkatoms writes only the optimal answer sets, each once. The
recorded case [`tests/transcripts/clingo/optn`](tests/transcripts/clingo/optn) asks clingo for every
optimum of

`program.lp`:

```clingo
{in(1);in(2);in(3)} = 1.
:~ in(3). [1@1]
:~ in(X). [1@2, X]
```

clingo reports `in(3)`, then the better `in(1)`; then it restarts its numbering and lists every
optimum, `in(1)` again and `in(2)`. mkatoms writes the two optima, and `-x` keeps every answer set
reported:

```console
$ clingo --opt-mode=optN -n 0 program.lp | mkatoms
in(1)
::endmodel
in(2)
::endmodel
$ clingo --opt-mode=optN -n 0 program.lp | mkatoms -x
in(3)
::endmodel
in(1)
::endmodel
in(1)
::endmodel
in(2)
::endmodel
```

DLV 2, WASP and zetesis report the optima of the same program each in its own way. DLV 2 prints
the first optimum with its cost, then every optimum without one, the first again; WASP prints the
optima without costs, then one cost; zetesis prints only the optima. mkatoms writes the same two
optima from each, in the order reported.

[`tests/transcripts/dlv/optn`](tests/transcripts/dlv/optn):

```console
$ dlv2 -n 0 --printonlyoptimum program.lp | mkatoms
in(1)
::endmodel
in(2)
::endmodel
```

[`tests/transcripts/wasp/optn`](tests/transcripts/wasp/optn):

```console
$ gringo -o smodels program.lp | wasp -n 0 --printonlyoptimum | mkatoms
in(2)
::endmodel
in(1)
::endmodel
```

[`tests/transcripts/zetesis/tied-optima`](tests/transcripts/zetesis/tied-optima):

```console
$ zetesis solve --all program.lp | mkatoms
in(1)
::endmodel
in(2)
::endmodel
```

## Runs that conclude nothing

A run is conclusive when the solver states its conclusion, its statistics do not show its search
cut short, and, in an optimisation, the solver proves its optimum. DLV 2 and WASP print no
conclusion for a satisfiable run: the end of their output after one or more answer sets concludes
it. For an inconclusive run, mkatoms writes what the run established, names on standard error what
it lacks, and exits 1. The recorded case
[`tests/transcripts/clingo/opt-limited`](tests/transcripts/clingo/opt-limited) stops clingo at its
first answer set, before the optimum is proven:

```console
$ clingo -n 1 program.lp | mkatoms
in(2)
::endmodel
mkatoms: optimality was not proven
$ echo $?
1
```

A conclusive run without answer sets writes the line `*** no models found.`, or
`%*** no models found.` with `-a`. The recorded case
[`tests/transcripts/clingo/unsat`](tests/transcripts/clingo/unsat):

```console
$ clingo program.lp | mkatoms
*** no models found.
$ echo $?
0
```

## Refusals

What mkatoms cannot read it refuses, with the line, what it refused and an excerpt, and exits 3.
Brave and cautious consequences, for one, are printed as answer sets, each followed by a
`Consequences:` line, so they are refused at the first line that shows them. The recorded case
[`tests/transcripts/clingo/brave`](tests/transcripts/clingo/brave):

```console
$ clingo --enum-mode=brave program.lp | mkatoms
mkatoms: line 6: unsupported solver mode: Consequences: [6;7]
$ echo $?
3
```

A refusal can come after output was written: any refusal after an answer set was written leaves it
written, as when a run is found at its end to be in an unsupported mode, a shown term is met under
`-a`, or a malformed entry line follows an answer set already written. Exit status 3 says that such
output must not be trusted.

## Usage

mkatoms reads standard input only, and takes no other argument than its options:

```console
$ mkatoms --help
mkatoms [OPTION]... < SOLVER-OUTPUT

  -a, --facts              write each atom as a fact; marker %%endmodel
  -m, --meta-model         write entries as holds_in(E,K), K numbering the answer sets
  -n, --no-marker          omit the end-of-answer-set marker
  -x, --all-answer-sets    keep every reported answer set; ignore optimisation
  -s, --solver=NAME        clingo | clingcon | zetesis | dlv | wasp   (default: recognise)
  -h, --help               print usage and exit
  -V, --version            print the version and exit
$ mkatoms --version
mkatoms 3.0.0
```

The command line follows GNU conventions. Short options cluster, as in `-ma`. `-s` takes the
solver's name as the rest of its cluster or as the next argument, as in `-swasp` or `-s wasp`, and
`--solver` after `=` or as the next argument. `--` ends the options. A long option is never
abbreviated, and an unknown option is a usage error.

Without `--solver`, mkatoms recognises the solver from the banner that begins its output, such as
`clingo version 5.8.2`, or, in a transcript without a preamble, from its first non-blank line:
clasp's answer header, as in `Answer: 1 (Time: 0.000s)`, which clingo and clingcon print, or a
brace line such as `{a, b}`, which DLV 2 and WASP print. zetesis's answer header, `Answer: 1`,
states no time, so a zetesis transcript without its preamble needs `--solver zetesis`.

## Exit statuses

| Status | Meaning |
| --- | --- |
| `0` | A conclusive run, its answer sets written; or the usage or the version printed. |
| `1` | An inconclusive run: the input held no solver output, the solver reached no conclusion or stated that its result is unknown, the input ended inside an answer set, the search was cut short, or optimality was not proven. What the run established is written, and a diagnostic names what it lacks. |
| `2` | A usage error, reported with `Try 'mkatoms --help'.` |
| `3` | A refused transcript, reported with the line, what was refused and an excerpt. Output written before the refusal must not be trusted. |
| `4` | A failure to read the input or to write the output, or memory exhausted (`mkatoms: out of memory`). A pipe whose reader has closed it, as `\| head` closes it, ends mkatoms instead by the signal SIGPIPE, with no diagnostic, where SIGPIPE has its default action and is not blocked; where SIGPIPE is ignored or blocked, the write fails, and mkatoms exits 4 with its diagnostic. |

Answer sets go to standard output and diagnostics to standard error, each diagnostic a line that
begins `mkatoms: `, which a usage error follows with the line `Try 'mkatoms --help'.`. A diagnostic
writes as `\xHH` each byte it quotes that is neither printable ASCII nor part of a well-formed UTF-8
character at or above U+00A0, and each byte of a bidirectional formatting character, so that input
can neither drive the terminal nor reorder how a line displays.

## Supported solvers

mkatoms reads the default text output of the solvers in the versions whose transcripts the
recorded cases under [`tests/transcripts`](tests/transcripts) hold, named here as their banners
print them:

| Solver | Banner | `--solver` |
| --- | --- | --- |
| clingo | `clingo version 5.8.2` | `clingo` |
| clingcon | `clingcon version 5.2.1` | `clingcon` |
| zetesis | `zetesis 0.8.0 \| …` | `zetesis` |
| DLV 2 | `DLV 2.1.2` | `dlv` |
| WASP | `WASP 2.0` | `wasp` |

A banner of another version is read the same way, and a version joins this table once its
transcripts are recorded. Structured output, such as clingo's `--outf=2` or zetesis's `--json`, is
not read.

Solver modes whose output means something other than the answer sets of one solving run are refused
where they can be recognised: multi-shot solving, brave and cautious consequences, those of clasp's
query algorithm (`--enum-mode=query`) among them, a `--quiet` level that withholds a cost line or an
answer set's entries in an optimisation, and a satisfiable conclusion that no answer set precedes,
as `--quiet=2` prints. Three more would defeat the selection of optima, so they are refused unless
`-x` keeps every answer set reported: `--opt-mode=enum`, a `--quiet` level that drops every cost
line, and two cost lines for one answer set, as clingcon prints for an `&minimize` beside a
`#minimize`.

## Installation

Building mkatoms needs CMake 3.23 or later and a C++23 compiler with its standard library, and
nothing else: no pixi, no presets and no network. From the source tree:

```sh
cmake -B build
cmake --build build
cmake --install build
```

The last command installs the command alone, as `bin/mkatoms` under CMake's default prefix;
`--prefix DIR` installs it under `DIR` instead. Under a generator of one configuration, such as the
default Unix Makefiles, a build given no build type builds Release.

The compilers verified are:

- Apple clang 21.0.0, the macOS system compiler, which the gate's plain build uses;
- clang 23.1.6 with libc++ 23.1.6, as `pixi.toml` pins them;
- g++ 16.2 with libstdc++, from Homebrew's `g++-16` on macOS.

## Platforms

macOS arm64 is verified: both toolchains and every check run there. Linux x86_64 is a platform of
`pixi.toml`, but no build there has been verified, so it is unverified. Linux arm64 is not
supported.

## Known limits

- clasp's `--solve-limit` ends a search with the same `+` on its `Models` count as a requested
  limit, and nothing else marks it, so such a run reads as stopped at its limit, and conclusive.
- WASP's query mode prints its cautious consequences as one brace line, and nothing else on
  standard output shows the mode, so such a run reads as satisfiable with one answer set.
- g++ 16's LeakSanitizer hangs on macOS arm64, so the g++ sanitizer preset runs without leak
  detection; the clang one detects leaks.
- libFuzzer's leak check at exit reports libFuzzer's own thread, so the fuzz tasks check each input
  for leaks but not the exit.
- Linux x86_64 is unverified.

## Use as a library

The command is a thin shell over the library, which holds every capability. The library's public
headers, under `include/mkatoms/`, give the byte sources and sinks, the solvers, the entries,
assignments, costs and answer sets, the events and the assembler, the views, the refusals, the
escaped form in which a diagnostic quotes text, the version, and one streaming entry point,
`mkatoms::transcribe`. It reads a transcript from a byte source and writes the answer sets that the
options select to a byte sink, returning the run's report or the failure that stopped it, a
refusal or an I/O failure, as a value. The library throws only `std::bad_alloc`, when memory is
exhausted, and passes on what a caller's byte source or sink throws. No third-party type appears in
the headers.

The plain build installs only the command. A program uses the library from the source tree,
through CMake's `add_subdirectory`, or `FetchContent_Declare` and `FetchContent_MakeAvailable`,
linking the `mkatoms` target, which requires C++23 of whatever links it. A minimal consumer that
writes the optimal answer sets as facts, with the source tree in its subdirectory `mkatoms`:

`CMakeLists.txt`:

```cmake
cmake_minimum_required(VERSION 3.23)
project(facts LANGUAGES CXX)

add_subdirectory(mkatoms)
add_executable(facts facts.cpp)
target_link_libraries(facts PRIVATE mkatoms)
```

`facts.cpp`:

```cpp
#include <mkatoms/io.hpp>
#include <mkatoms/transcribe.hpp>

#include <cstdio>
#include <cstdlib>
#include <expected>

// Writes as facts the optimal answer sets read from standard input; fails unless conclusive.
int main() {
    mkatoms::FileSource input{*stdin};
    mkatoms::FileSink output{*stdout};
    const mkatoms::Options options{.view = {.form = mkatoms::Form::facts}};
    const std::expected<mkatoms::Report, mkatoms::Failure> report =
        mkatoms::transcribe(input, output, options);
    const bool conclusive = report && report->outcome.status == mkatoms::Status::conclusive;
    return conclusive ? EXIT_SUCCESS : EXIT_FAILURE;
}
```

It builds as any CMake project:

```sh
cmake -B build
cmake --build build
```

and on the recorded case [`tests/transcripts/clingo/optn`](tests/transcripts/clingo/optn) it
writes:

```console
$ clingo --opt-mode=optN -n 0 program.lp | build/facts
in(1).
%%endmodel
in(2).
%%endmodel
$ echo $?
0
```

The design of record, [`docs/design/mkatoms.md`](docs/design/mkatoms.md), describes the library's
surface in its §6.7.

## Development

The CMake presets make development builds, which switch on what a plain build never needs: fatal
warnings, every one of clang's but the exclusions that `cmake/warnings.cmake` names, and a set of
g++'s; the g++ 16.2 check; and the tests, the benchmarks, the fuzz target and mkatoms 2.20, with
their downloads. For development, [pixi](https://pixi.sh) is an option that provides the pinned
toolchain, clang 23.1.6 with libc++ 23.1.6, CMake 4.5, Ninja, the LLVM tools, Python and the
analysis tools; the environment in which the presets build; and the gate:

```sh
pixi run test
pixi run gate
```

`pixi run test` runs both suites, clang with libc++ and g++ with libstdc++. `pixi run gate` runs
every check, and its exit status is the verdict. On macOS, the development builds also need two
Homebrew packages: `gcc`, for the g++ 16 of the g++ presets, and `llvm`, for the LLVM 23 of the
mutation preset. [`CONTRIBUTING.md`](CONTRIBUTING.md) gives the standard the work is held to.

## Layout

```text
include/mkatoms/    the public headers
src/                the library
app/                the command
tests/              the unit, property, recorded-case and differential tests
tests/transcripts/  the recorded cases
fuzz/  bench/       the fuzz target and the benchmarks
tools/              the gate, its checks and the transcript recorder
original/           mkatoms 2.20, unmodified
docs/               the design of record, the vocabulary and the threat model
```

## Documentation

- [`docs/design/mkatoms.md`](docs/design/mkatoms.md), the design of record.
- [`docs/vocabulary.md`](docs/vocabulary.md), the registry of the names mkatoms uses.
- [`docs/security/threat-model.md`](docs/security/threat-model.md), the threat model.
- [`CONTRIBUTING.md`](CONTRIBUTING.md), the standard the work is held to.
- [`CHANGELOG.md`](CHANGELOG.md), what each version changes, and what 3.0.0 changes from 2.20.
- [`SECURITY.md`](SECURITY.md), how to report a vulnerability.

## Credit

mkatoms is Marcello Balduccini's, from its first version in 1999 to release 2.20 in 2024; this
version is a new implementation of the program. mkatoms 2.20 ships unmodified in
[`original/`](original/), with his permission; [`original/README.md`](original/README.md) gives its
provenance and its licence.

## Licence

MIT © 2026 Gregory Gelfond. See [LICENSE](LICENSE). The archive under `original/` keeps its own
notice and is not covered by it.
