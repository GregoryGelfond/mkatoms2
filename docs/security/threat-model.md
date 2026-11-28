# mkatoms threat model

The security posture of record for mkatoms: what it defends, at which entry points, by which code,
checked by which tests, and what lies outside the model. The design of record is
[`docs/design/mkatoms.md`](../design/mkatoms.md); a reference of the form "§N" is to it.

## 1. Premise

The input may be wholly adversarial (§11). mkatoms reads whatever bytes reach its standard input,
which a solver, a file or an attacker may have written, in reads of whatever sizes the stream
gives. Nothing in it is trusted: not its banner, its line lengths, its encoding, its terms or its
statements of conclusion.

The binary runs no process and opens no file except standard streams. It reads standard input,
writes answer sets to standard output and diagnostics to standard error, and reads no environment
variable. The library reads only the byte source it is given, and writes only to the byte sinks it
is given.

## 2. Assets

1. **The answer.** What mkatoms writes under exit status 0 is what the transcript establishes. A
   plausible but wrong answer, a non-optimal answer set written as optimal or "no models found" for
   a run that reached no conclusion, is the paramount failure (§2).
2. **The process.** No input crashes it, hangs it or drives its allocation without bound (§2).
3. **The terminal of whoever reads the diagnostics.** No input reaches it but as text that can
   neither drive it nor reorder how it displays.

## 3. Entry points

| entry point | what crosses it | who controls it |
|---|---|---|
| standard input, or the library's `ByteSource` | the transcript: any bytes, of any length, in reads of any size | the adversary |
| the command line | the arguments after the program's name | the caller, who may pass on untrusted text |
| standard output and standard error, or the library's `ByteSink` | writes, which may fail | the environment |

There is no other: no file, no process, no environment variable, no network.

## 4. Threats and mitigations

### 4.1 Unbounded memory

**Threat.** A transcript that drives allocation without bound: one endless line, endless answer
sets, or an endless optimisation.

**Mitigation.** Memory is the line reader's buffer, which holds the longest line and at most an I/O
chunk more; the open answer set and at most one candidate; and the output gathered and not yet
written, less than an I/O chunk and one rendered answer set (§8).
- The line reader reads at most an I/O chunk at a time (`include/mkatoms/io.hpp:33`,
  `src/io.cpp:175`) and drops the bytes of the lines it has returned before each read
  (`src/io.cpp:164–168`).
- The assembler holds the open answer set and one candidate, and swaps their storage rather than
  keeping a superseded one (`src/assembler.cpp:245–254`).
- Transcription writes the rendered output once an I/O chunk of it has gathered
  (`src/transcribe.cpp:81–87`), and before each read of its input (`src/transcribe.cpp:104–106`),
  so what it holds unwritten (`src/transcribe.cpp:91`) stays below an I/O chunk and one rendered
  answer set.
- Exhausted memory is diagnosed, not an abort: the command catches `std::bad_alloc` and writes
  `mkatoms: out of memory`, prepared before the run so that writing it allocates nothing, and exits
  4 (`app/command.cpp:31`, `app/command.cpp:155–158`).

**Checks.** `tests/allocation_test.cpp:99` ("a line reader's storage does not grow with its
input"), `tests/allocation_test.cpp:87` ("the diagnostic of exhausted memory is written without
allocating"), `tests/command_test.cpp:29` and `tests/command_test.cpp:37`, and the fuzz target,
`fuzz/transcribe_fuzz.cpp`, which `pixi run fuzz` runs with a limit of 2048 MB of resident memory.

**Residual.** A line is held whole, so memory grows with the longest line, as the solver's did
when it printed it (§8). There is no fixed limit.

### 4.2 Unbounded time

**Threat.** A transcript whose reading takes time out of proportion to its length: a quadratic path,
or a loop that does not end.

**Mitigation.** Every path is linear (§8). The line reader searches each byte for a newline once,
resuming where the last search stopped (`src/io.cpp:122–128`). The scanner steps through each
entry line once (`src/term_scanner.cpp:104`), and the assembler's work for each event is in
proportion to its line.

**Checks.** `tests/scaling_test.cpp:66` ("transcription time grows linearly"), whose tripwire bounds
the work on a doubled input, and the fuzz target, which `pixi run fuzz` runs with a limit of 10
seconds for each input.

### 4.3 Stack exhaustion through nesting

**Threat.** A term nested deeper than any stack, such as `f(f(f(…)))`, driving a recursive scanner
past its stack.

**Mitigation.** No walk over input recurses. The term scanner is an automaton whose open groups are
an explicit stack on the heap (`src/term_scanner.hpp:52`), stepped by one loop
(`src/term_scanner.cpp:104`).

**Check.** `tests/entry_test.cpp:99` ("deep nesting is scanned without recursion").

### 4.4 Control of the terminal through diagnostics

**Threat.** A refused line, or an argument that a usage error names, holding an escape sequence, a
C1 control or a bidirectional formatting character, which the diagnostic that quotes it would pass
to the terminal: driving it, or reordering how the excerpt displays.

**Mitigation.** A diagnostic quotes text only through `mkatoms::escaped`
(`src/escaped.cpp:165–178`). Printable ASCII and each well-formed UTF-8 character at or above U+00A0
pass as they are, except a C1 control or a bidirectional formatting character
(`src/escaped.cpp:144–156`); every other byte is written `\xHH` (`src/escaped.cpp:159–161`). A
refusal's excerpt (`app/command.cpp:58`) and each argument that a usage error names
(`app/command_line.cpp:115`) are escaped.

**Checks.** `tests/escaped_test.cpp:27`, `tests/escaped_test.cpp:65`, `tests/escaped_test.cpp:98`
and `tests/escaped_test.cpp:116`, for control bytes, bidirectional formatting characters, C1
controls and malformed UTF-8; `tests/cli_test.cpp:173` ("an excerpt holding ESC prints it as an
escape") and `tests/cli_test.cpp:183`, for a right-to-left override; and
`tests/command_line_test.cpp:147`, for an argument with a control byte.

### 4.5 An excerpt cut inside a character

**Threat.** A refusal's excerpt cut inside a UTF-8 character, leaving a malformed sequence in what
the diagnostic quotes.

**Mitigation.** An excerpt holds at most 80 bytes (`include/mkatoms/refusal.hpp:49`), cut at a
character boundary (`src/refusal.cpp:58–67`).

**Checks.** `tests/refusal_test.cpp:62` ("an excerpt never ends inside a UTF-8 character") and
`tests/refusal_test.cpp:71`.

### 4.6 A plausible but wrong answer

**Threat.** A transcript crafted so that mkatoms writes a non-optimal answer set as optimal, writes
an optimum twice, or writes "no models found" for a run that concluded nothing, and exits 0.

**Mitigation.** mkatoms reads only what it recognises, and refuses the rest.
- Within the protocol region, a line that the solver's protocol does not list is refused, as in
  `src/classify/clasp_lines.cpp:207` and `src/classify/brace_lines.cpp:97`.
- A banner after the first non-blank line begins another transcript, and is refused
  (`src/classify/classifier.cpp:27–28`). A first non-blank line that no supported solver begins
  with is refused, and so is the banner of another solver than the one named
  (`src/transcribe.cpp:32–39`).
- The assembler refuses a cost of another shape, a cost worse than the best so far, and a better
  cost after settled answer sets were emitted (`src/assembler.cpp:263–280`), a second cost for one
  answer set (`src/assembler.cpp:157–164`), and an optimisation it cannot rank
  (`src/assembler.cpp:192–204`). It states the run's status from what the run established
  (`src/assembler.cpp:306–323`).
- The no-models line is written only for a conclusive run that emitted no answer set
  (`src/transcribe.cpp:44–47`).
- An inconclusive run exits 1 and names what it lacks, and a refused one exits 3
  (`app/command.cpp:35–51`, `app/command.cpp:110–124`).

**Checks.** Every recorded case, under both selections (`tests/transcripts_test.cpp:142`, "each
recorded transcript is read as expected"); the assembler's refusals (`tests/assembler_test.cpp:179`,
`:195`, `:210`, `:223`, `:240`, `:285`, `:292` and `:299`); the properties that the optimal
emissions are a subsequence of every reported one, that the emitted optima share one cost, and
that each optimum is emitted once (`tests/assembler_property_test.cpp:300`, `:309` and `:320`);
the classifiers' refusals (`tests/clasp_lines_test.cpp:246`, `tests/solver_test.cpp:192` and
`tests/transcribe_test.cpp:209`); and the differential against mkatoms 2.20
(`tests/differential_test.cpp`).

### 4.7 Costs beyond the integers

**Threat.** A weight or a level too large for the integers it is compared in, wrapping to a smaller
one.

**Mitigation.** Weights and levels are read into 64 bits, and one that does not fit is refused as
`cost_out_of_range` (`src/digits.hpp:28`, `src/cost.cpp:37`).

**Checks.** `tests/cost_test.cpp:113` ("a weight beyond 64 bits is refused") and
`tests/cost_test.cpp:124`.

### 4.8 Failed and interrupted input and output

**Threat.** A read that a signal interrupts taken for the end of the input, or a failed read or
write passed over in silence.

**Mitigation.** A read that a signal interrupts is repeated (`src/io.cpp:76–88`). A failure to read
or write is an I/O failure with the C library's error number (`include/mkatoms/io.hpp:19–27`), which
the command diagnoses and ends with exit status 4 (`app/command.cpp:127–130`). A write to a pipe
whose reader has closed it is the exception where SIGPIPE has its default action and is not blocked:
no code of the library or the command handles the signal, so it ends the process at once, as it ends
most commands, with no diagnostic and without exit status 4. Where SIGPIPE is ignored or blocked,
the write fails, and the command diagnoses it and exits 4 like any other failure to write.

**Checks.** `tests/io_test.cpp:205` ("a read that a signal interrupts is repeated"),
`tests/cli_test.cpp:216` ("an input that cannot be read exits 4 with its diagnostic"),
`tests/cli_test.cpp:223`, `tests/cli_test.cpp:230` ("a closed downstream pipe ends the run without
diagnostics"), `tests/cli_test.cpp:243` ("a closed downstream pipe, where SIGPIPE is ignored, exits
4 with its diagnostic") and `tests/cli_test.cpp:249` (the same, where SIGPIPE is blocked).

### 4.9 Output that a later refusal voids

**Threat.** A consumer that reads mkatoms's output as it streams takes in answer sets of a run that
a later line shows to be unreadable, such as a second solve.

**Mitigation.** The exit status: 3 says that output written before the refusal must not be trusted
(§6.6). mkatoms writes what it has rendered before each read, so a consumer that must trust what it
reads waits for the exit status.

**Check.** The recorded cases refused after output, such as
`tests/transcripts/synthetic/concatenated`, whose expected output precedes its refusal at line 14.

### 4.10 Running a program or opening a file

**Threat.** Input that makes mkatoms run a program, open a file or read its environment.

**Mitigation.** There is nothing to abuse. The command binds the standard streams
(`app/main.cpp:30–32`); the file source reads with POSIX `read` on its stream's descriptor
(`src/io.cpp:90–92`); and no code of the library or the command runs a process, opens a file or
reads the environment.

**Check.** By inspection: a search of `src`, `include` and `app` finds no `fopen`, `popen`,
`posix_spawn`, `system`, `exec` or `getenv`.

## 5. Outside the model

- **The truth of what the solver states.** mkatoms reads a transcript; it does not ground, solve or
  check an answer set against a program. A forged transcript that states a false conclusion, cost
  or answer set in its solver's own protocol is read as stated.
- **The bytes of the answer sets.** Standard output carries each entry as the solver printed it. A
  string may hold any byte, an escape sequence included, and the views write it as it is, since a
  filter that rewrote its data would change the answer; only diagnostics are escaped. Whoever
  shows mkatoms's standard output on a terminal shows the solver's text.
- **Two modes that read as supported ones.** clasp's `--solve-limit` reads as a search stopped at
  its requested limit, and WASP's query mode as one answer set (§5.4).
- **A caller's byte source and sink.** In library use, they are the caller's trusted code, and what
  they throw passes through transcription (`src/io.cpp:174–185`).
- **The operating system's limits.** An out-of-memory killer may end the process before an
  allocation fails.
- **The development toolchain and the test libraries.** They build only the development builds,
  never the installed command, which the plain build makes without fetching anything. Every fetched
  source is pinned by SHA-256 (`cmake/test-dependencies.cmake`, `tools/fetch-mull.sh`).
- **Other platforms.** macOS arm64 is verified; Linux x86_64 is unverified, and Windows is not
  supported.
