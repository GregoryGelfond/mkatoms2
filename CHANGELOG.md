# Changelog

All notable changes to mkatoms are recorded here.

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and mkatoms adheres to
[Semantic Versioning](https://semver.org/spec/v2.0.0.html): the command line, what it writes, its
exit statuses and the library's public headers are the public contract, and a change that breaks
any of them bumps the major.

## 3.0.0 — Unreleased

A new implementation of Marcello Balduccini's mkatoms, in C++23 under the MIT licence, and the
successor to his 2.20, whose numbering its version continues. It keeps the options of 2.20, `-a`,
`-m`, `-n` and `-x`, its answer sets written one atom per line, and its markers, `::endmodel` and
`%%endmodel`, except as listed here.

### Added

- Input from clingo 5.8, clingcon 5.2, zetesis 0.8, DLV 2.1.2 and WASP 2.0. The solver is
  recognised from its banner or, in a transcript without a preamble, from its first non-blank
  line, or named with `-s` or `--solver`.
- Long options: `--facts`, `--meta-model`, `--no-marker` and `--all-answer-sets` for 2.20's four,
  `--help` beside its `-h`, and `-V` or `--version`. Short options cluster, as in `-ma`.
- Exit statuses: `0` for a conclusive run, `1` for an inconclusive one, `2` for a usage error, `3`
  for a refused transcript, and `4` for a failure to read or write, or memory exhausted.
- Refusals of what cannot be read: a line outside the solver's protocol, and the output of a solver
  mode that does not transcribe answer sets, such as multi-shot solving or brave and cautious
  consequences. Each refusal gives its line, what was refused and an excerpt.
- The library that the command is a thin shell over, used from the source tree through CMake's
  `add_subdirectory` or `FetchContent`.

### Changed

- An optimisation writes its optimal answer sets, each once, for every solver and mode. 2.20 was
  correct for clingo's `--opt-mode=opt` only: for `optN` it printed only the last answer set, and
  for DLV 2 and WASP every reported answer set, the suboptimal ones and those reported again
  included.
- `-m` numbers the answer sets from 1, as 2.20's help says; 2.20 numbered them from 0.
- clingcon's assignments are written as atoms, `clingcon_assignment(x,1)`; 2.20 wrote them as
  tokens, `x=1.` under `-a`.
- A shown term, such as the integer that `#show 3.` adds, is written `holds_in(3,K)` under `-m` and
  refused under `-a` alone; 2.20 wrote non-facts such as `3.`. `neg(…)` never applies to a negative
  number.
- A string that ends in an escaped backslash, such as `"a\\"`, ends at the quote after `\\`; 2.20
  read `\\"` as an escaped quote, so the string ran on into the next entry.
- Interrupted and quiet-mode runs are read from the statistics, or refused; 2.20 treated them like
  complete runs.
- `*** no models found.` is written only for a conclusive run; 2.20 also wrote it when the solver
  failed or concluded nothing.
- Errors go to standard error, with the exit statuses above. 2.20 wrote them on standard output,
  and exited 1 only for an unrecognised option, or a temporary file that it could not make, reopen
  or read; it exited 0 otherwise.
- `-h` and `--help` write the usage to standard output; 2.20's `-h` wrote it to standard error.
- A line of any length is read; 2.20 read through a buffer of 100 KiB, with continuation.
- No temporary file is written. 2.20 wrote each answer set to a temporary file, which it overwrote
  for the next answer set and removed at the end.

### Removed

- The output of smodels, cmodels, the original DLV and a standalone clasp is not read.
- 2.20's undocumented `-t`, and its `getone` and `getall` scripts, are not carried over.
