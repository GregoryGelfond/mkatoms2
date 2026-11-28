# mkatoms — design

mkatoms reads what an answer-set solver prints and writes the answer sets it reports. This
document is its design of record.

**Audience.** A C++ engineer fluent in C++20/23 and its tooling, who knows answer set programming
and has seen clingo's output. This document is self-contained: it relies only on public sources and
on evidence in the repository. A reference of the form "§N" is to this document.

---

## 1. What it is, and why

**mkatoms** is Marcello Balduccini's filter for answer-set solver output. It dates from 1999; the
latest release of his is 2.20, from 2024-02-15. It reads a solver's output on standard input, writes
each answer set one atom per line with a marker line after each, and drops the statistics.

Its options are:
- `-a` writes the atoms as facts.
- `-m` writes one meta-model of `holds_in(L,K)` atoms.
- `-n` drops the marker.
- `-x` keeps every answer set of an optimisation run.

It recognises the output of smodels, cmodels, the original DLV, and clasp/clingo.

**mkatoms 3.0.0** is its successor: a new implementation in modern C++, under the MIT licence. It
- performs every operation 2.20 performs, with consistent short and long options;
- reads the output of **clingo, clingcon, zetesis, DLV 2 and WASP**;
- is maintainable, and takes in a new solver at small, local cost; and
- is as fast as the problem allows, with the speed measured rather than asserted.

The original stays in the repository unmodified, as a credited archive. Marcello Balduccini has
given permission to redistribute it.

## 2. Goals, non-goals, anti-goals

**Goals**
- **G1.** Every operation of 2.20 (§7), behind the options of §6.8.
- **G2.** Input from clingo 5.8, clingcon 5.2, zetesis 0.8, DLV 2.1.2 and WASP 2.0, in their default
  text output (§5). A version counts as supported once its transcripts are recorded in the test
  suite; other versions join the same way.
- **G3.** A new solver costs one classifier and its transcript tests. The assembler, the views and
  the command line do not change (§6).
- **G4.** Correct selection of optimal answer sets for every supported solver and mode (§5.3, §6.3).
  2.20 gets this wrong for clingo's `--opt-mode=optN`, for DLV 2 and for WASP.
- **G5.** Every check passes under clang with libc++ and under g++ with libstdc++.
- **G6.** Throughput at least that of 2.20 on every measured shape, with memory bounded as §8
  states.

**Non-goals**
- Running solvers. mkatoms is a filter: it never spawns a process or resolves `PATH`. The `getone`
  and `getall` scripts are not carried over.
- The output of smodels, cmodels and the original DLV, and 2.20's undocumented `-t`.
- Structured solver output, such as clingo's `--outf=2` or zetesis's `--json`.
- Solver modes whose output means something other than "answer sets of one solving run" (§5.4):
  - multi-shot runs;
  - consequence enumeration (`--enum-mode=brave|cautious`);
  - `--opt-mode=enum`;
  - `--quiet` levels that suppress cost lines.

  They are refused where they can be recognised, and documented as unsupported.
- Windows as a supported platform. The code stays portable C++, so it is not ruled out later.
- Interpreting atoms beyond their syntax: nothing is grounded or evaluated.

**Anti-goals** (failures even if everything else works)
- A plausible but wrong answer: a non-optimal answer set presented as optimal, or "no models found"
  for a run that reached no conclusion.
- A crash, hang or unbounded allocation on any input.
- The selection logic written once per solver.

## 3. Constraints

- **Licence.** MIT, © 2026 Gregory Gelfond. The archived original keeps its own notice ("All Rights
  Reserved"). It is redistributed with its author's permission and is outside the MIT grant.
- **Language standard.** C++23. Only features that both libraries implement are used, and building
  and testing with both toolchains proves it. CONTRIBUTING names the C++23 features the code relies
  on.
- **Toolchains.**
  - **clang 23.1.6 with libc++ 23.1.6**, from the project's pixi environment (conda-forge).
  - **g++ 16.2.0 with libstdc++**:
    - on macOS arm64, from Homebrew (`g++-16`), the only native libstdc++ for macOS. The
      development presets check its version.
    - on Linux x86_64, from conda-forge.
  - Build: CMake 4.5 and Ninja.
  - LLVM tools 23.1.6: clang-tools (clang-tidy, clang-format, clangd), llvm-tools (llvm-cov,
    llvm-profdata) and compiler-rt (sanitizer and libFuzzer runtimes).
  - **Test and measurement libraries** (Catch2 3.16, RapidCheck, Google Benchmark 1.10) are built
    from pinned source, checked by SHA-256, once per standard library. conda-forge's prebuilt
    copies each link against only one standard library per platform.
  - Analysis tools: lizard 1.26 and PMD 7.19.
  - Mull 0.39.1 for LLVM 23, which is not on conda-forge. It comes from its GitHub release, pinned
    by checksum. That release has an LLVM 23 build for macOS arm64 only, so mutation testing runs on
    macOS arm64. Its compiler plugin links Homebrew's LLVM, so the mutation preset builds with
    Homebrew's clang 23.1, whose version the preset checks.
- **A plain source build.**
  - `cmake -B build`, `cmake --build build` and `cmake --install build` build and install the
    `mkatoms` command.
  - This needs only CMake and a C++23 compiler that implements the features the code uses: no
    pixi, no presets, no Ninja and no network.
  - The toolchains above are the project's development and verification toolchains. The
    development presets switch on what a plain build never requires:
    - the g++ 16.2 check;
    - the warnings that `cmake/warnings.cmake` names, all fatal: every one of clang's but the
      exclusions named there, and a set of g++'s;
    - the tests, the benchmarks and the fuzz target, with their downloads;
    - mkatoms 2.20, built from the archive.
  - A plain build uses the compiler's default warnings.
  - The gate builds and installs mkatoms plainly with the macOS system compiler, and the README
    gives the steps.
- **The bar for C++.** In the development builds, every clang warning but the named exclusions, and
  a set of g++'s, all fatal. No warning of any kind anywhere in the build (compiler, linker or
  CMake, including the third-party test libraries), checked by the gate from a clean build. A
  strict, curated static analyser. Clean under AddressSanitizer and UndefinedBehaviorSanitizer. pixi
  holds the clang toolchain and the tools, project-scoped, and on Linux x86_64 g++ as well; on macOS
  arm64, the g++ presets and the mutation preset build with Homebrew's g++ 16 and LLVM 23.
- **Dependencies.** The library and the binary depend on the C++ standard library alone, with one
  platform exception: reading a stream's bytes as they arrive uses POSIX `read` and `fileno`, in the
  file source only, because standard C++ has no read that returns before its buffer fills. A
  Windows port would replace that one function. Third-party code appears only in tests, benchmarks
  and tools, and no third-party type appears in the public API.
- **Platforms.** macOS arm64 is the verified platform: both toolchains and every check run there.
  Linux x86_64 stays in the manifest and the presets, and the code stays portable, but it is not
  claimed as verified until a Linux host runs the gate. Linux arm64 is not supported, because
  conda-forge has no libc++ 23 for it.

## 4. Approaches considered

- **A. One reader per solver.** Five self-contained readers behind one interface.
  - Each solver reads easily in isolation.
  - The optimisation-selection logic is written five times, which is the defect class of 2.20:
    selection handled for clingo and nowhere else.
  - A new solver is a copy of the nearest reader.
- **B. Two style readers plus per-solver settings.** One reader for clingo-style `Answer:` output,
  one for DLV-style braces, each parameterised by per-solver settings.
  - Less duplication.
  - Each solver's quirks become flags on a shared reader, so a new quirk means editing shared code.
- **C. Per-solver line classifiers feeding one shared assembler, with views** (chosen).
  - Each solver contributes a classifier that turns its lines into typed events.
  - One assembler turns events into answer sets and decides which to emit.
  - Views render them.
  - Spelling lives in the classifiers and meaning in the assembler. The five solvers report the same
    things in different spellings, and C gives that fact one place in the code.
  - The extra layer, the event type, is the domain vocabulary (§6.1), not ceremony.

Rust was weighed as the implementation language and ruled out on two grounds: no dependency on a
Rust foundation library is wanted here, and performance is to be pursued in C++.

## 5. The domain: what the solvers print

The evidence is transcripts recorded with clingo 5.8.2, clingcon 5.2.1, zetesis 0.8.0, DLV 2.1.2 and
WASP 2.0 (the `alviano/wasp` repository at commit `4332268`). They are the test suite's recorded
cases (§9), under `tests/transcripts/`. A solver's recorded case holds its program and its exact
command line, and was recorded on macOS arm64 with these solvers:
- DLV 2.1.2's official static build;
- WASP built from source at the commit above;
- clingo and clingcon from conda-forge;
- zetesis 0.8.0.

A synthetic case, whose output is written by hand, holds neither.

Each classifier is confirmed against its solver's printing code where that code is public, and its
tests cite the file:
- clasp's text output, for clingo and clingcon;
- clingcon's assignment and cost printing;
- zetesis;
- WASP's output builders.

DLV 2 is closed-source, so its classifier rests on transcripts.

### 5.1 Two families

The entries of an answer set (§5.2) are listed space-separated in the clingo family and separated by
`, ` in the DLV family.

| | clingo 5.8 | clingcon 5.2 | zetesis 0.8 | DLV 2.1.2 | WASP 2.0 |
|---|---|---|---|---|---|
| preamble | `clingo version 5.8.2`, `Reading from …`, `Solving...` | `clingcon version 5.2.1`, `Reading from …`, `Solving...` | `zetesis 0.8.0 \| …`, `Backend: …` | `DLV 2.1.2`, blank line | `WASP 2.0`, blank line |
| answer set | `Answer: N (Time: …)` or `Answer: N`, then one entry line; an enumeration's `Consequences: […]` lines and `Update: N (Time: …)` headers, refused `unsupported_mode` | as clingo | `Answer: N`, then one entry line | `{a, b}` | `{a, b}` |
| empty answer set | an empty entry line | an empty entry line | an empty entry line | `{}` | `{}` |
| assignments | — | `Assignment:`, then one line `x=1 y=3` | — | — | — |
| cost | `Optimization: c₁ … cₖ`, highest priority first; `Progression : …`, skipped | `Cost: c`, for `&minimize`; clasp's `Optimization: …`, for a `#minimize`; `Progression : …`, skipped | `Optimization: …` | `COST w@l …`, highest level first; the bounds `COST LB: …` and `COST UB: …`, skipped, as WASP prints them, since a WASP transcript without its banner is read as DLV 2's | `COST w@l …`; its bounds, `COST LB: …` and `COST UB: …`, skipped |
| optimum proven | `OPTIMUM FOUND` | `SATISFIABLE` after an exhaustive search: the `Models : N` statistic has no `+`; `OPTIMUM FOUND`, for a `#minimize` | `OPTIMUM FOUND`; `Optimum proved; …` after `INCOMPLETE: …` | `OPTIMUM` | `OPTIMUM` |
| unsatisfiable | `UNSATISFIABLE` | `UNSATISFIABLE` | `UNSATISFIABLE` | `INCOHERENT` | `INCOHERENT` |
| other conclusions | `SATISFIABLE`, `UNKNOWN` | `SATISFIABLE`, `UNKNOWN` | `SATISFIABLE`; `INCOMPLETE: …`, read as unknown | none: a satisfiable run just ends | none |
| postamble | statistics, of which `INTERRUPTED`, `TIME LIMIT`, `Models : N` or `N+`, `Optimum`, `Optimal` and `Optimization` are read, `Brave`, `Cautious` and `Consequences` refused, and the rest skipped | as clingo | `Models: N`, alone or with `(answer limit reached)` or `(search incomplete)`; `Time: …`, `Publication: …` and `Search coverage: …`, skipped | — | — |

### 5.2 Entries in output lines

Each entry of an answer-set line is a ground term. It is one of two kinds.

- **Atom:** a symbolic constant or a function term, optionally strongly negated with a leading `-`.
  Examples: `a`, `-a`, `f(g(1),"x")`.
- **Shown term:** any other ground term. clingo prints these for `#show t : body.` Examples:
  integers (including negative ones, such as `-3`), strings, tuples (`(a,b)`), `#inf` and `#sup`.

Arguments nest, and double-quoted strings may contain spaces, commas and escaped quotes (`"q\"z"`).
Splitting a line into entries therefore tracks parenthesis depth and string state. A space or `, `
at depth 0, outside a string, separates entries.

`-3` is a negative integer, so it is a shown term. `-a` is a strongly negated atom. The leading `-`
alone does not tell them apart.

A clingcon assignment `x=1` is not an atom. It pairs a variable, which is a ground term, with an
integer.

### 5.3 How optimisation is reported

This is the heart of the problem. The solvers differ as follows.

- **clingo, `--opt-mode=opt`** (default): each improving answer set is followed by `Optimization:`,
  and `OPTIMUM FOUND` follows once the optimum is proven.
- **clingo, `--opt-mode=optN`**: the improving answer sets come first. Then every optimal answer set
  is enumerated: the numbering restarts at 1, and each carries the optimal cost. This includes the
  last improving answer set again. Then `OPTIMUM FOUND`.
- **zetesis**: prints only optimal answer sets, every tied optimum with `--all`, each with
  `Optimization:`. Then `OPTIMUM FOUND`.
- **DLV 2**, by mode:
  - default: the optimum, `COST`, `OPTIMUM`;
  - `-n 0`: the optimum with `COST`, the optimum again without `COST`, then `OPTIMUM`;
  - `-n 0 --printonlyoptimum`: the first optimum with `COST`, then every optimal answer set
    without `COST` (the first one again), then `OPTIMUM`.
- **WASP**, by mode:
  - default: each improving answer set with `COST`, then `OPTIMUM`;
  - `-n 0`: as default, then the optimum again without `COST`, then `OPTIMUM`;
  - `-n 0 --printonlyoptimum`: the optimal answer sets without `COST`, then one `COST`, then
    `OPTIMUM`.
- **clingcon `&minimize`**: each improving answer set carries `Cost: c`, printed by `app/main.cc`
  at tag v5.2.1. The run ends `SATISFIABLE`, not `OPTIMUM FOUND`. Since clingcon 5.1.0, a program
  with `&minimize` enumerates all models by default (its changelog, item #69), so the search runs to
  exhaustion, and an exhausted search has proven its last answer set optimal. Exhaustion shows in
  the `Models : N` statistic. `N+` means the search stopped before exhaustion, at a requested limit
  or by an interruption, so optimality is unproven.

### 5.4 Conclusions and failures

A run is **conclusive** when the solver states a conclusion:
- clingo family: `SATISFIABLE`, `UNSATISFIABLE` or `OPTIMUM FOUND`;
- DLV family: `INCOHERENT` or `OPTIMUM`, or the input ends after one or more answer sets with no
  answer set left incomplete.

A run is **inconclusive** in these cases:
- `UNKNOWN`. clingo prints this after a parse error, with `Models : 0+`.
- zetesis's `INCOMPLETE: …` verdict. When delivery of the answer sets stopped, zetesis 0.8.0 follows
  it with `Publication: incomplete; complete model records: N` and `Search coverage: …`, as
  `crates/zetesis-cli/src/view/human.rs` at v0.8.0 prints them. Both are read as statistics, since
  the search itself may have been exhausted.
- No conclusion at all. DLV 2 prints only its banner on stdout when its parser fails.
- The input ends inside an answer set's lines.
- An optimisation run ends without proof of optimality.
- The statistics show the run was cut short: clasp's `INTERRUPTED` or `TIME LIMIT` line, or
  zetesis's `(search incomplete)`.

Stopping at the number of answer sets requested is different, and conclusive. Examples are a `+` on
clasp's `Models` count, which clingo's default `-n 1` prints, and zetesis's
`(answer limit reached)`. It is no proof of optimality, though, so an optimisation run stopped there
writes the best answer set found, as 2.20 does, with a diagnostic, and is inconclusive (§6.3,
§6.6). clasp prints the same `+` on any incomplete run, so after `INTERRUPTED`, `TIME LIMIT` or
`UNKNOWN` it adds nothing and is skipped.

**Reading the statistics.** In the clingo family, the meaning of a run's last line can depend on
the statistics after it. An interrupted enumeration still ends `SATISFIABLE`, and only the
statistics say it was cut short. So the lines of the postamble that change the meaning are read,
and the rest is skipped. Their exact spellings come from clasp's text output
(`src/clasp_output.cpp`) and zetesis's.

clasp prints those lines in its summary, before any statistics section. A postamble line that is
neither blank nor `key : value` begins the detailed statistics, and everything after it is skipped.
Examples are clingcon's `Clingcon` and `--stats=2`'s `============ Thread Stats ============`. So
`--stats` at any level is read, and a thread's own `Models` line is never taken for the run's. The
lines that begin a run, a solve call or an answer set, and the status words, are still refused
there.

**Unsupported modes.** These are refused when recognised, under both selections, because their lines
do not transcribe answer sets:
- a second `Solving...` (multi-shot);
- brave or cautious enumeration, cautious enumeration by clasp's query algorithm
  (`--enum-mode=query`) among it: its `Consequences:` lines, the `Update:` header that clasp gives a
  refined estimate, or, when a `--quiet` level drops those, the `Brave`, `Cautious` and
  `Consequences` statistics, which clasp prints in no other mode. Its estimates then look like
  answer sets until the postamble.
- a satisfiable conclusion (`SATISFIABLE`, `OPTIMUM FOUND` or `OPTIMUM`) with no answer set reported
  before it. `clingo --quiet=2` prints its conclusion so. `clingo -V0` prints no banner and no
  answer header, so, with `--solver clingo`, its entry lines read as preamble, and its conclusion as
  one with no answer set before it; without `--solver`, its first line names no solver (§6.5).
  Writing "no models found" for it would be false.
- a `--quiet` level that withholds clasp's cost line from some answer sets of an optimisation run,
  or their entry lines. Otherwise clasp prints `Optimization:` with every answer set of such a run.
  So an `Optimization:` line in the protocol region is refused after an answer set printed without
  one, as `--quiet=0,1` prints when it repeats the last answer set with its cost, and in place of an
  entry line, as `--quiet=1,0`, `2,0` and `2,1` print. Read as written, a `--quiet=0,1` run would
  emit answer sets that are not optimal, and its last answer set twice. clingcon's own `Cost:` line
  is printed at every level.

Three more protect the selection of optima, so they are refused under the default selection only:
- `--opt-mode=enum`, which enumerates answer sets with their costs without optimising them. Its
  `OPTIMUM FOUND` proves nothing: under `--quiet=1` it follows only the last answer set
  enumerated, whatever its cost. A cost worse than the best so far shows the mode. So does clasp's
  summary: `Optimum` is printed for any run with costs, but `Optimal` and `Optimization` only for a
  run that optimised (`clasp_output.cpp` 818–823; `Summary::optimize()` is false when the minimize
  mode is `enumerate`). The summary line after `Optimum` that is neither of those is refused.
- a `--quiet` level that drops every cost line, so that an optimisation run looks like ordinary
  enumeration until its end. It is caught there: `OPTIMUM FOUND` as the run's conclusion, or an
  optimisation statistic, in a run that reported no costs, is refused. zetesis's `Optimum proved; …`
  after `INCOMPLETE: …` is no conclusion, so a zetesis run that published no answer set reads as
  unknown.
- two cost lines for one answer set, as clingcon prints for an `&minimize` beside a `#minimize`. The
  run does not rank the two objectives.

Under `-x` nothing is selected (§6.3): every reported answer set is written as reported, and none of
these three modes that protect the selection of optima is refused.

Three modes are refused only as unrecognised lines, or not at all:
- clasp's verbosity above 1 adds timing lines to the preamble, which are skipped, and progress
  lines to the protocol region, which are refused as unrecognised;
- WASP's query mode prints its cautious consequences as one ordinary brace line. Nothing else on
  stdout shows the mode, so such a run reads as satisfiable with one answer set. This is a known
  limit.
- clasp's `--solve-limit` stops a search with the same `+` on its `Models` count as a requested
  limit, and nothing else marks it. So `clingo -n 0 --solve-limit=200`, ending `Models : 14+`,
  reads as stopped at its limit. This is a known limit.

By the time a refusal is recognised, output may have been written, and the exit status (§6.6) says
not to trust it.

## 6. Architecture

### 6.1 Vocabulary

These are the design's terms. The glossary, `docs/vocabulary.md`, is the registry of names: one
concept, one name.

- **transcript**: the solver output read on standard input.
- **line**: one line of the transcript, with its terminator (`\n` or `\r\n`) removed.
- **classifier**: a protocol's map from lines to events. Each solver names the protocol it prints
  (§6.2).
- **event**: a classified line, one of:
  - *preamble*;
  - *answer begins*;
  - *settled answer sets follow*;
  - *entries*;
  - *assignments follow*;
  - *assignments*;
  - *cost reported*;
  - *optimum proven*;
  - *satisfiable*;
  - *unsatisfiable*;
  - *unknown*;
  - *search exhausted*;
  - *search stopped at limit*: the search stopped before completing at a limit set on it, other
    than time, such as the number of answer sets requested (§5.4);
  - *search cut short*;
  - *optimisation reported*: a cost statistic in the postamble;
  - *costs not optimised*: clasp's summary shows a run that reported costs without optimising them
    (§5.4);
  - *ignorable*: an informational protocol line, such as clasp's `Progression` or WASP's bound
    lines;
  - *postamble*.
- **entry**: one element of an answer-set line, either an *atom* or a *shown term* (§5.2), validated
  on input.
- **assignment**: a clingcon variable and its integer value.
- **cost**: weights by priority. clingo's is positional; the DLV family's is levelled.
- **answer set**: entries, plus assignments where the solver prints them, plus a cost where
  reported.
- **candidate**: the costed answer set with the best cost so far, not yet emitted.
- **selection**: which answer sets are emitted: *optimal* (default) or *every reported* (`-x`).
- **conclusion**: what the solver concluded.
- **view**: a function from an emitted answer set to bytes: *plain*, *facts*, *meta-model*.
- **refusal**: a typed statement that the input cannot be read, with line number, kind and excerpt.

### 6.2 Classifiers

There is one classifier per output protocol: clasp's, which clingo prints, clingcon's, zetesis's,
and the brace format that DLV 2 and WASP share. Each solver is one row of a single table, which
names its name, its banner and the protocol it prints. Every lookup reads that table, including the
solver named on the command line and the classifier a banner picks. So a new solver that prints a
known protocol is one enumerator and one row, and a new protocol is one more classifier. Every
classifier declares the event, if any, that the end of the transcript gives. Each classifier maps a
line, together with its small expected-line state, to exactly one event or a refusal.

The state records only what the protocol fixes. In the clingo family, the line after `Answer:` is
the entry line even when it is empty, and the line after `Assignment:` is the assignments line.

The two families share the splitting and validation of entries. The clingo, clingcon and zetesis
classifiers share the clingo-family lines and differ only where their solvers differ: clingcon's
assignments and `Cost:` line, and zetesis's preamble and statistics.

Within the protocol region, from the first line the solver's protocol lists to the conclusion, an
unrecognised line is a refusal. Such lines are an answer set or its cost, a bound, a conclusion,
and for clasp anything after its `Solving...`. The preamble before it is skipped, so a
conclusion before any answer set is a conclusion, not preamble. In the postamble, only the lines
that change the run's meaning are read (§5.4); the rest is skipped. Skipping ignores what a line
says, not what it marks: a second `Solving...`, and any solver's banner after the first non-blank
line, are refused wherever they stand, since each begins another solve or transcript.

### 6.3 The assembler

The assembler consumes events and emits answer sets as early as their status allows. It holds at
most one **candidate**.

With selection *every reported* (`-x`), each answer set is emitted when complete, in order,
including one the solver reports again.

With selection *optimal* (the default), an answer set is complete when the next line shows that
nothing more belongs to it, and it is then handled as follows. Costs compare lexicographically from
the highest priority; within a run they always have the same shape.

Some reported answer sets are **settled**: the solver will not supersede or restate them, so they
are emitted as reported. Where settled answer sets begin is recognised from the solver's position in
its protocol, never from content:
- clingo: the classifier sees an `Answer:` number not greater than the one before it. `optN`
  restarts its numbering when it lists every optimum, the candidate included. When `--quiet=1` hides
  the answer sets before the optima, nothing restarts; the second optimum then shows it, by a cost
  equal to the candidate's (rule 4).
- DLV 2 and WASP: the assembler sees an answer set complete without a cost after costs have been
  reported. Only completion shows that no cost followed it.
- zetesis: the classifier marks every answer set settled from the first, because zetesis reports
  only optima, each once.

The rules:

1. **Without a cost, before any cost, not settled:** emitted. This covers ordinary enumeration.
2. **Settled:** emitted as reported. At the first settled answer set, a pending candidate is
   dropped, because it is reported again among them.
3. **Not settled, with a cost that is the first or strictly better than the candidate's:** it
   becomes the candidate, and the previous candidate is dropped as not optimal.
4. **Not settled, with a cost equal to the candidate's:**
   - on an answer set that no header announced (DLV 2 and WASP): a restatement, as WASP's
     optimisation prints. It replaces the candidate, so an answer set reported again at an equal
     cost is never emitted twice.
   - on a numbered answer set (clingo, clingcon, zetesis): another optimum. A numbered protocol
     shows a repeat by restarting its numbering, so an equal cost under a new number is a different
     answer set. The candidate and it are emitted, and settled answer sets begin. clasp prints this
     when `--opt-mode=optN` lists its optima under `--quiet=1`, and under `--opt-mode=enum`, which
     the default selection refuses at its summary (§5.4).
5. **Not settled, with a cost worse than the candidate's:** a refusal. No supported solver does
   this, so it means an unknown protocol.
6. **On a proof of optimality:** the pending candidate is emitted. The proof is `OPTIMUM FOUND`,
   `OPTIMUM`, or `SATISFIABLE` followed by *search exhausted*, which is how clingcon proves its
   optimum (§5.3).
7. **At the end of input with a candidate still pending:** the candidate is emitted as the best
   found, and the run is inconclusive, optimality unproven (§6.6).

A run that reported costs is optimality unproven unless a proof came, whatever it emitted. Settled
answer sets and other optima decide what is emitted, never whether it is proven: `clingo
--opt-mode=enum,9 -n 2` can print two answer sets of equal cost, above the optimum, and stop at its
limit. clasp's optN, zetesis and DLV 2/WASP print their proof even when stopped at a requested
limit.

A cost of a different shape from the candidate's is refused, and so is a strictly better cost after
a settled answer set was emitted, and a settled answer set's cost worse than the best so far. Answer
sets are never compared by content. Two distinct optima that print identically, because the show
directives hide what tells them apart, are both emitted when both are settled. Checked against every
transcript in §5.3, and against WASP's restated optima, these rules emit each optimum once. They
hold one candidate at a time, so memory does not grow with the number of answer sets.

### 6.4 Views

The answer sets emitted are numbered K = 1, 2, …, as 2.20's help documents. Within an answer set,
entries are written in the order reported, then its assignments, each as the atom
`clingcon_assignment(V,N)`.

- **plain**: each entry on its own line, then the marker `::endmodel`.
- **facts** (`-a`): each atom followed by `.`, then the marker `%%endmodel`. A shown term cannot be
  written as a fact (`3.` is not one), so it is refused, naming the term (exit status 3). The
  refusal comes when its answer set is emitted, at the line being read then, and its excerpt is the
  term. An answer set that is never emitted is never refused for it.
- **meta-model** (`-m`): each entry E written `holds_in(E,K)`. This is a valid atom for every kind
  of entry.
  - With `-a`, it is followed by `.`, and a strongly negated atom `-p(…)` is written
    `holds_in(neg(p(…)),K)`. A negative integer is never rewritten.
  - Without `-a`, no marker is written, as in 2.20.
- **`-n`**: no marker.
- **No answer sets.** When a *conclusive* run emits none, the line `*** no models found.` is
  written, or `%*** no models found.` with `-a`, as in 2.20. An inconclusive run writes no such line
  (§6.6).
- **Line endings.** Output uses `\n`. Input accepts `\n` and `\r\n`.

### 6.5 Recognising the solver

The solver is named with `--solver`, or recognised from the transcript:
- by its preamble's banner, always with its version: `clingo version 5.8.2`, `clingcon version …`,
  `zetesis 0.8.0 |`, `DLV 2.1.2`, `WASP 2.0`, each with any version. A version has a dot, so no
  answer set's entry line can look like a banner, since `5.8` is not a term. Or,
- without one, by the first protocol line. `Answer: N (Time: …)` means clasp, which has always
  printed the time since 3.4, while zetesis never does. It is read with clingcon's classifier, which
  accepts clingo's lines. A whole brace line `{…}` means the DLV family, read as DLV 2.

Within the brace family, and between clingo and clingcon, the selection rule does not depend on
which solver it is. Between clasp and zetesis it does, since zetesis's answer sets are settled
(§6.3). An `Answer: N` without a time could be either, so it is refused as unrecognised input,
and `--solver` names the solver.

Input that matches no family is refused. So is input whose first non-blank line is a banner of
another solver than the one `--solver` names: the named solver's classifier would skip that
transcript's lines as its preamble and conclude nothing.

### 6.6 Diagnostics, refusals and exit status

Data goes to standard output, and diagnostics to standard error. Exit statuses:

| status | meaning |
|---|---|
| 0 | conclusive run, rendered |
| 1 | inconclusive run: no conclusion, `UNKNOWN`, truncated input, a search cut short, or optimality unproven. What was established is rendered, and a diagnostic names what is missing. |
| 2 | usage error |
| 3 | input refused, with the line number, kind and an excerpt. Any refusal after an answer set was written leaves it written, as when a run is found at its end to be in an unsupported mode (§5.4), a shown term is met under `-a`, or a malformed entry line follows an answer set already emitted. The status then means that output must not be trusted. A refusal raised at the end of input is reported at the input's last line. A malformed line is refused once the answer set before it is complete, which that line shows, as a header shows it. A diagnostic writes what it quotes with every byte that is neither printable ASCII nor part of a well-formed UTF-8 character at or above U+00A0 shown as `\xHH`, so input cannot drive the terminal. The bytes of a bidirectional formatting character (U+061C, U+200E, U+200F, U+202A–U+202E, U+2066–U+2069) are shown as `\xHH` too, so input cannot reorder how an excerpt displays. |
| 4 | I/O failure, or memory exhausted: `mkatoms: out of memory` rather than an abort |

### 6.7 Library surface

The capability lives in a library, and the binary is a thin shell over it: it maps arguments, reads
and writes standard streams, and turns outcomes into exit statuses. Its names are the glossary's.
The surface comprises:
- the solver enumeration;
- the options: the solver, if one is named, the selection, and the view options: the form, the
  wrapping (the meta-model) and the marker;
- validated `Entry` (atom or shown term) and `Assignment`, `Cost`, `AnswerSet`, the run's `Status`,
  `Outcome` and `Report`, and a typed `Refusal`;
- the escaped form in which a diagnostic writes text it quotes (§6.6), so that the binary quotes
  through the library;
- one streaming entry point, from a byte source and options to an emitted sequence plus an outcome,
  with errors as values; and
- the views, as functions from (answer set, K, options) to bytes.

mkatoms reports its own failures as values. The only exception that the library throws is
`std::bad_alloc`, and it passes on what a caller's byte source or sink throws; the command turns
`std::bad_alloc` into exit status 4 without allocating (§6.6). No third-party type appears in the
API.

### 6.8 Command line

The binary is `mkatoms`, version 3.0.0: a drop-in successor, whose version does not collide with
2.20's own numbering. Its command line:

```
mkatoms [OPTION]... < SOLVER-OUTPUT

  -a, --facts              write each atom as a fact; marker %%endmodel
  -m, --meta-model         write entries as holds_in(E,K), K numbering the answer sets
  -n, --no-marker          omit the end-of-answer-set marker
  -x, --all-answer-sets    keep every reported answer set; ignore optimisation
  -s, --solver=NAME        clingo | clingcon | zetesis | dlv | wasp   (default: recognise)
  -h, --help               print usage and exit
  -V, --version            print the version and exit
```

It follows GNU conventions:
- short options cluster (`-am`);
- `--` ends the options;
- `--solver NAME` and `--solver=NAME` are both accepted;
- abbreviated long options are not accepted;
- an unknown option is a usage error, reported on standard error;
- there are no positional arguments: input is standard input only, as in 2.20.

## 7. 2.20's behaviour: what carries over and what changes

| | mkatoms 2.20 | mkatoms 3.0.0 |
|---|---|---|
| one atom per line, `::endmodel` | yes | same |
| `-a`: facts, `%%endmodel` | yes | same (`--facts`) |
| `-m`: `holds_in(L,K)` | K starts at **0**, although its help says 1-based | K starts at 1, as its help says |
| `-m -a`: `-p` written `neg(p)` | yes | same |
| `-n`, `-x` | yes | same |
| optimisation | correct for clingo `opt` only. `optN` printed only the last answer set; DLV 2 and WASP printed every reported answer set, including suboptimal ones and those reported again | the optimal answer sets, each once, for every solver (§6.3) |
| clingcon assignments | written as tokens, `x=1.` under `-a` | `clingcon_assignment(x,1)` |
| shown terms (`#show t : body.`) | passed through; under `-a`, written as non-facts such as `3.` | passed through. `-m` gives `holds_in(t,K)`; `-a` alone refuses them; `neg(…)` never applies to a negative number |
| a string ending in an escaped backslash, such as `"a\\"` | `\\"` read as an escaped quote, so the string runs on into the next entry | the string ends at the quote after `\\` (§5.2) |
| interrupted or quiet-mode runs | treated like complete runs | read from the statistics, or refused (§5.4) |
| "no models found" | also printed when the solver failed or concluded nothing | conclusive runs only |
| errors | on standard output; exit 1 for an unrecognised option, or a temporary file that it could not make, reopen or read, and exit 0 otherwise | standard error, statuses as in §6.6 |
| inputs | smodels, cmodels, original DLV, clasp/clingo | clingo, clingcon, zetesis, DLV 2, WASP |
| long lines | 100 KiB buffer with continuation | no fixed limit (§8) |
| temporary files | one, rewritten for each answer set and removed at the end | none |
| `-t` | undocumented, internal | not carried over |

## 8. Performance and resource bounds

- **Single pass, no temporary files.** At most one candidate is held.
- **Memory** is the line reader's buffer, which holds the longest line and at most an I/O chunk
  more; the open answer set and at most one candidate; and the output gathered and not yet written,
  less than an I/O chunk and one rendered answer set. There are no fixed limits. The solver had to
  hold the same answer set itself.
- **I/O and allocation.**
  - Reads and writes go through large buffers, with no per-character stream operations.
  - An answer set's entries and assignments refer to its own copies of its entry and assignment
    lines. Only the lines of two events refer to the line reader's buffer: `event::Entries`'s entry
    line and `event::Assignments`'s assignment line.
  - The candidate lives in reusable storage.
  - Nothing is allocated per entry on the plain path.
- **Linear time on every path.** A quadratic on any path over unbounded input is a defect. The test
  suite carries a scaling tripwire: work on a doubled input must stay within a stated factor.
- **Measurement.**
  - Google Benchmark for each stage: classification, splitting and rendering.
  - hyperfine for end-to-end runs against 2.20, built from the archive.
  - Generated transcripts:
    - a million small answer sets;
    - one answer set of a million atoms;
    - long and escape-heavy strings;
    - optimisation runs with many improving answer sets.
  - Both toolchains. The stage benchmarks report Google Benchmark's bytes per second, which it shows
    in binary units. The end-to-end runs report each program's MB/s, the transcript's bytes over 10⁶
    times hyperfine's mean time, and its peak resident memory.
  - No performance claim without a measurement behind it.

## 9. Verification

- **Test-first.** Each behaviour starts as a failing test, seen to fail for the expected reason.
  Then the smallest change that passes it, then refactoring with the behaviour pinned.
- **Recorded cases.** Each recorded case holds a transcript (`output.txt`), and the output and exit
  status expected of mkatoms under each selection (`expected-optimal.txt`, `expected-all.txt`,
  `expected-status`, `expected-status-all`), with its solver named where it has one. A case whose
  reading by recognition, with no solver named, differs from that reading also holds its status
  under each selection (`expected-status-recognised`, `expected-status-all-recognised`) and, where
  it writes any, its output (`expected-optimal-recognised.txt`, `expected-all-recognised.txt`). A
  case that a solver printed also holds its program and its command; a synthetic case, whose output
  is written by hand, holds neither. The cases:
  - ordinary enumeration;
  - the empty answer set;
  - unsatisfiable;
  - every optimisation mode in §5.3;
  - `UNKNOWN` and truncated runs;
  - runs that end with no conclusion;
  - runs cut short: interrupted, or under a model limit;
  - each unsupported mode of §5.4: refused, or, for a known limit, read as §5.4 says;
  - strings with spaces, commas and escaped quotes;
  - strong negation, and negative integers;
  - shown terms (`#show t : body.`);
  - clingcon assignments with costs.
- **Differential against 2.20.** mkatoms is compared with 2.20, built from the archive, exactly
  where 2.20 is correct, for the formats it reads: clasp's, and the brace format that DLV 2 and WASP
  share. Each recorded case is compared under each option set for which 2.20 reads the run right,
  the meta-model up to the index base. The known differences in §7 are excluded by name, per option
  set.
- **Properties (RapidCheck).**
  - Splitting a rendered list of generated well-formed entries returns the list, for both
    separators. The generated entries include atoms, shown terms, strings, nesting, strong negation
    and negative integers.
  - The default selection is contained in the `-x` selection.
  - Emitted optima carry equal costs, and each reported optimum is emitted exactly once.
  - The views agree with one another: facts is plain plus `.`; meta-model numbering increases by one
    per answer set.
- **Fuzzing (libFuzzer, clang, ASan+UBSan).** The streaming entry point is fuzzed with a corpus
  seeded from the recorded transcripts. The obligation is totality: an answer for every input, with
  no crash, hang or unbounded allocation.
- **Sanitizers.** The whole suite runs under ASan+UBSan with both compilers. Homebrew's g++ 16.2
  supports both on macOS arm64.
- **Both standard libraries.** The whole suite runs under clang with libc++ and under g++ 16 with
  libstdc++.
- **Mutation (Mull, clang build).** Every surviving mutant is killed by a new test or its code is
  deleted. Equivalent mutants are listed with their reasons.
- **CRAP.** Below 10 for every function outside the tests, the benchmarks and the fuzz target
  included. It is computed from lizard's modified cyclomatic complexity (`lizard -m`), and from
  each function's line coverage over lizard's span of it, read from llvm-cov's segments.
- **Duplication.** No block of 40 tokens or more, about five lines, found more than once, as PMD's
  copy-paste detector finds them with its C++ tokenizer.
- **Coverage floor.** Lines and branches, measured with llvm-cov, raised deliberately, and read file
  by file.
  - The check prints each file's line and branch coverage.
  - It holds a floor for the totals, and a floor that every file must reach.
  - Both floors are the measured figures rounded down, and each is raised deliberately.
- **Static checks.** clang-tidy clean, warnings fatal on both compilers, and clang-format checked.
- **One entry point.** `pixi run gate` runs all of the above except the fuzzing campaign and the
  benchmarks, and its exit status is the verdict.

## 10. Toolchain and build

- **pixi.** `pixi.toml` and `pixi.lock` carry the toolchains of §3. Each test, bench and fuzz task
  configures and builds its own preset, then runs its tests, benchmarks or fuzz target:
  `test-clang`, `test-gcc`, `test-asan`, `test-gcc-asan`, `bench-clang`, `bench-gcc`, `fuzz` and
  `fuzz-seeds`. `test` runs `test-clang` and then `test-gcc`, and `bench` runs `bench-clang` and
  then `bench-gcc`. `format` applies clang-format's layout. The checks are `format-check`, `dup`,
  `tidy`, `lint-py`, `type-py`, `test-py`, `coverage`, `crap`, `warnings`, `plain-build` and
  `readme-examples`. `gate` runs the checks, the four suites and `fuzz-seeds`, one at a time, and
  stops at the first that fails; on macOS arm64 it runs `fetch-mull` first, which downloads Mull,
  checks it by SHA-256 and unpacks it into the pixi environment, and `mutate` last. Mull is never
  committed.
- **CMake presets.**
  - `clang-libcxx-{debug,release,asan,coverage,fuzz,mutation}`;
  - `gcc-libstdcxx-{debug,release,asan}`.
  - `CMAKE_EXPORT_COMPILE_COMMANDS` is on, for clangd.
- **Warnings**, fatal on both compilers.
  - clang: `-Weverything -Werror`, with each exclusion named and its reason written beside it. For
    example `-Wno-c++98-compat`, `-Wno-c++98-compat-pedantic`, `-Wno-padded`.
  - g++: `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Wold-style-cast
    -Wuseless-cast -Wduplicated-cond -Wduplicated-branches -Wlogical-op -Wnull-dereference
    -Wdouble-promotion -Wformat=2 -Wcast-qual -Wcast-align=strict -Wimplicit-fallthrough=5
    -Wmissing-declarations -Wnon-virtual-dtor -Woverloaded-virtual -Wredundant-decls -Wundef
    -Werror`.
- **clang-tidy**, a clean and commonly accepted setup.
  - These groups: `bugprone-*`, `cert-*`, `clang-analyzer-*`, `cppcoreguidelines-*`, `misc-*`,
    `modernize-*`, `performance-*`, `portability-*`, `readability-*`.
  - The commonly disabled noisy or house-style checks are off, each named with its reason.
  - `WarningsAsErrors: '*'`. No `NOLINT` without a reason on the same line.
- **Formatting and style.**
  - clang-format with LLVM's style, changed only to a 4-space indent and 100 columns, matching
    rustfmt's defaults.
  - Conventional leading return types.
  - Python tooling is checked with ruff (lint, and black-compatible formatting) and
    `mypy --strict`.
- **No hosted CI.** GitHub Actions are limited, so `pixi run gate`, run locally, is the verification
  of record. A pull request states what the gate ran.

## 11. Repository and presentation

```
mkatoms/
  CMakeLists.txt  CMakePresets.json  pixi.toml  pixi.lock  mull.yml  ruff.toml
  .clang-format  .clang-tidy  .clangd  .gitattributes  .gitignore
  cmake/                 the warning flags and the fetched test libraries
  include/mkatoms/…      public headers
  src/…                  library
  app/…                  the command
  tests/…                unit, property, recorded-case and differential tests
  tests/transcripts/<solver>/<case>/   a recorded case; synthetic/ holds those written by hand
  fuzz/  bench/  tools/  (tools/: the gate and its checks, such as the CRAP score)
  original/mkatoms-2.20.tar.gz   unmodified; original/README.md: provenance, credit, permission, licence status
  docs/design/mkatoms.md  docs/vocabulary.md  docs/security/threat-model.md
  README.md  CONTRIBUTING.md  CHANGELOG.md  SECURITY.md  LICENSE
```

- **Original archive.** `original/mkatoms-2.20.tar.gz` is made from a working copy of
  `MKAtoms/trunk` from the ASKLab Subversion repository at revision 4913, with `mkatoms.c` at
  revision 4914, the commit of release 2.20; each of its files is identical to its pristine copy.
  Its checksum is recorded in `original/README.md`.
- **Family files.** The repository reads as one family with its sibling projects, so the family
  files match their siblings' current versions. The siblings are the public repositories
  `GregoryGelfond/morphe` and `GregoryGelfond/keryx`. In the README:
  - "mkatoms is …, and only that";
  - usage, with examples produced by running the binary;
  - exit statuses;
  - credit to Marcello Balduccini and to the original.
- **Threat model.** The input may be wholly adversarial. The binary runs no process and opens no
  file except standard streams.
- **Engineering practice.** CONTRIBUTING states the practice that the work is held to.
- **Code comments are laconic.** A comment states what its function does, not how or why, and no
  comment refers to a design document.
- **Commits** are in the author's name and voice: a plain imperative subject and a body giving the
  why, with no tool attribution.
