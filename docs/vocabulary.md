# Vocabulary

The registry of the names mkatoms uses: one concept, one name.

- **transcript**: the solver output read on standard input.
- **line**: one line of the transcript, with its terminator (`\n` or `\r\n`) removed. A carriage
  return that no newline follows is part of its line.
- **blank line**: an empty line. A transcript's **first non-blank line** picks its classifier.
- **line number**: a line's position in the transcript, counting from 1.
- **refers to**: a value refers to what it reads when it holds no copy of it, so the value is valid
  only while the owner of what it reads lives. The **lifetime bound** (`MKATOMS_LIFETIME_BOUND`),
  after a parameter or after a member function's parameter list, marks the function's result as
  referring to that parameter or to its object, so that clang can diagnose a value that refers to
  a temporary after the temporary ends.
- **line reader** (`LineReader`): reads a transcript's lines from a byte source, whatever their
  length. The next line it returns (`next`) refers to the reader until the next call, and its line
  number (`line_number`) is how many lines it has returned.
- **byte source** (`ByteSource`): gives the bytes of a transcript, a read at a time, and reads none
  only at the end of the input. A **file source** (`FileSource`) gives those of a C stream, such as
  standard input, as they arrive: each read returns the bytes the stream has ready. Its read is an
  **uninterrupted read** (`uninterrupted_read`): one read, repeated while a signal interrupts it.
- **byte sink** (`ByteSink`): takes the bytes written to it, delivering each write before it
  returns. A **file sink** (`FileSink`) writes them to a C stream, such as standard output, and
  flushes them.
- **I/O chunk** (`io_chunk_bytes`): the most bytes read at a time, and how many bytes of output
  gather before a write is due.
- **clingo family**: clingo, clingcon and zetesis, which begin each answer set with an answer
  header and state their conclusion with a status word.
- **DLV family**: DLV 2 and WASP, which print each answer set as a brace line and state a
  conclusion only for an optimum or for a program without answer sets.
- **banner**: the line that opens a solver's preamble and names the solver and its version, such
  as `clingo version 5.8.2` or `DLV 2.1.2`. A line is a banner only with its version, which has a
  dot, so no answer set's entry line can look like one. A banner after the first non-blank line
  begins another transcript, so it is refused wherever it stands.
- **preamble**: the lines before the protocol region: the banner and the lines that follow it,
  such as clasp's `Reading from program.lp`. It ends with clasp's `Solving...`, or before the
  first protocol line, wherever that stands, so no protocol line is skipped. Its lines are
  skipped, except a banner after the first non-blank line, which is refused.
- **protocol region**: the lines of the search, from the end of the preamble to the conclusion.
  Its **protocol lines** are those the solver's protocol lists: the answer sets and their costs,
  the bound lines, clasp's `Progression`, `Update:` and `Consequences:`, and the status words.
  `Update:` and `Consequences:` are refused `unsupported_mode`, even before `Solving...`. Any
  other line there is refused. A transcript without a preamble begins with it.
- **answer header**: the line that begins an answer set in the clingo family, `Answer: N`, which
  clasp follows with the time it was found, as in `Answer: 1 (Time: 0.000s)`.
- **status word**: the line that states a solver's conclusion, such as `SATISFIABLE`,
  `UNSATISFIABLE`, `OPTIMUM FOUND`, clasp's `UNKNOWN`, zetesis's `INCOMPLETE: …`, or the DLV
  family's `OPTIMUM` and `INCOHERENT`.
- **bound line**: a line that reports a bound of the optimum, such as WASP's `COST LB: 1` under
  `--printbounds`.
- **postamble**: the lines after the conclusion, such as the statistics. clasp's has two parts: its
  summary, then its detailed statistics.
- **summary**: the first part of clasp's postamble: a blank line and the statistics that clasp
  prints after its status word, such as `Models       : 2`, up to its detailed statistics. Only
  the statistics that change the run's meaning are read.
- **statistic**: a line of the postamble that names a key and its value, such as clasp's
  `Models       : 2`, whose key is padded with spaces, or zetesis's `Models: 2`.
- **detailed statistics**: the second part of clasp's postamble, from the first line after the
  summary that is neither blank nor a statistic, such as clingcon's `Clingcon` or
  `============ Thread Stats ============`, to the end. They are skipped, except a line that starts
  a run, a solve call or an answer set, or states a conclusion, which is refused.
- **solver** (`Solver`): one of the solvers whose output mkatoms reads: clingo, clingcon, zetesis,
  DLV 2 and WASP. Its **solver name** (`solver_name`) names it on the command line: `clingo`,
  `clingcon`, `zetesis`, `dlv` or `wasp`, which `solver_names` gives in that order, and
  `solver_named` gives the solver that a name names.
- **solver table** (`solver_table`): a row (`SolverRow`) for each solver: its solver name, the test
  of whether a line is its banner, and the **protocol** (`Protocol`) it prints, one of clasp's,
  clingcon's, zetesis's and the brace lines. Every lookup reads it: a solver by its name or its
  banner, the classifier of a solver's protocol, the solver names, which the usage lists, and the
  solver that an options byte names. A new solver that prints a known protocol is one enumerator
  and one row.
- **recognition** (`recognise`): naming the solver from a transcript's first non-blank line: by its
  banner, or, without a preamble, by its family's first protocol line. An answer header that states
  its time, as clasp prints it, is read as clingcon, whose lines include all of clingo's. One
  without a time, as zetesis prints it, is not recognised, since clasp and zetesis settle answer
  sets differently. A brace line is read as DLV 2. When the options name a solver, its classifier
  reads the transcript instead, unless the first non-blank line is another solver's banner, which is
  refused as `contradicting_banner`.
- **classifier**: a map from the lines of a protocol to events: clasp's (`ClaspLines`),
  clingcon's (`ClingconLines`), zetesis's (`ZetesisLines`), or the brace lines (`BraceLines`).
  Each declares the event, if any, that the end of the transcript gives (`finish`); only the brace
  lines give one, and the clingo family's three share the finish that gives none
  (`clingo_family::EndGivesNoEvent`). A `Classifier` holds the solver it was made for and the
  classifier of the protocol that the solver's row names. A line's **classification**
  (`Classification`) is its event, or the kind of its refusal.
- **event** (`Event`): a classified line, one of:
  - `event::Preamble`: a line of the preamble, such as the solver's banner.
  - `event::Ignorable`: an informational protocol line, such as clasp's `Progression` or WASP's
    bound lines.
  - `event::AnswerBegins`: the start of the next answer set the solver reports.
  - `event::SettledAnswersFollow`: the start of the first settled answer set; every answer set the
    solver reports after it is settled too.
  - `event::Entries`: an answer set's entry line, with the separator its solver uses.
  - `event::AssignmentsFollow`: the header announcing that an assignment line comes next.
  - `event::Assignments`: an answer set's assignment line.
  - `event::CostReported`: the cost of the answer set just reported.
  - `event::OptimumProven`: the solver's statement that it has proven the optimum, such as
    `OPTIMUM FOUND`, or zetesis's `Optimum proved; …` directly after `INCOMPLETE: …` or
    `Search coverage: …`.
  - `event::Satisfiable`: the conclusion that the program has an answer set.
  - `event::Unsatisfiable`: the conclusion that the program has no answer set.
  - `event::Unknown`: the solver's statement that it reached no conclusion.
  - `event::SearchExhausted`: a statistic showing that the search completed.
  - `event::SearchStoppedAtLimit`: a statistic showing that the search stopped before completing
    at a limit set on it, other than time: the requested number of answer sets, or another of
    clasp's search limits, such as `--solve-limit`. A clasp `+` after a statistic or conclusion
    that already shows the run incomplete adds nothing.
  - `event::SearchCutShort`: a statistic showing that the search stopped before completing, short
    of any requested limit.
  - `event::OptimisationReported`: a cost statistic in the postamble.
  - `event::CostsNotOptimised`: a statistic showing that the run did not optimise its costs, as
    under `--opt-mode=enum`: clasp's summary line after `Optimum`, when it is neither `Optimal`
    nor `Optimization`.
  - `event::Postamble`: a line after the conclusion that does not change the run's meaning.
- **term**: a ground term as a solver prints it: a symbol, such as `a` or `_b'`, with optional
  arguments and an optional leading `-` of strong negation; an integer; a string; a tuple; `#inf`;
  or `#sup`.
- **entry** (`Entry`): one element of an entry line, a term validated on input: an atom or a
  shown term.
  - **atom**: a symbolic constant or a function term, optionally strongly negated with a leading
    `-`. An atom is positive or negated.
  - An entry's kind (`EntryKind`) is one of:
    - **positive atom** (`EntryKind::positive_atom`): an atom without strong negation, such as `a`
      or `f(g(1),"x")`.
    - **negated atom** (`EntryKind::negated_atom`): an atom strongly negated with a leading `-`,
      such as `-a` or `-p(1)`.
    - **shown term** (`EntryKind::shown_term`): any other term, such as an integer (`-3`
      included), a string, a tuple, `#inf` or `#sup`.
- **entry line**: the line that lists an answer set's entries. In the clingo family it is the line
  after the answer header, even when empty; the DLV family prints it between braces, as in `{a, b}`.
  Splitting one at its separator (`split_entries`) gives its entries, each referring to the line.
- **brace line**: an entry line between braces, as the DLV family prints it, such as `{a, b}`.
- **assignment line**: the line that lists an answer set's clingcon assignments, after the header
  `Assignment:`, even when empty. Splitting one (`split_assignments`) gives its assignments, each
  referring to the line.
- **cost line**: the line that reports an answer set's cost, after its entry line: clasp's
  `Optimization: 1 0`, clingcon's `Cost: 2`, or the DLV family's `COST 1@2 0@1`. An optimisation
  prints clasp's cost line with every answer set unless a quiet level withholds it, so clasp's cost
  line is refused as `unsupported_mode` in place of an entry line, and after an answer set printed
  without one.
- **element**: one of the entries or assignments that a line lists, joined by its separator.
- **separator** (`Separator`): the text between the elements of a line. An entry line uses one
  space in the clingo family (`Separator::space`) and `, ` in the DLV family
  (`Separator::comma_space`); an assignment line uses one space.
- **assignment** (`Assignment`): a clingcon variable, which is a term, and its integer value,
  printed `x=1`. An assignment line separates them with single spaces.
- **cost** (`Cost`): weights by priority (`weights`), compared from the highest priority down, a
  lower cost being better. clingo's is positional (`Cost::positional`), as in `Optimization: 1 0`,
  highest priority first; the DLV family's is levelled (`Cost::levelled`), each weight tagged with
  its level, as in `COST 1@2 0@1`, a higher level being a higher priority. A cost's **shape** is its
  levels, if it is levelled, or its number of weights, if it is positional; `same_shape` tells
  whether two costs have the same shape. Costs of one shape compare by their weights; costs of
  different shapes are unordered.
- **answer set** (`AnswerSet`): entries (`entries`), plus assignments where the solver prints them
  (`assignments`), plus a cost where reported (`cost`). It owns the text that its entries and
  assignments refer to, so it can be copied, moved and reused. Its entries and its assignments are
  replaced with those of an entry line and of an assignment line (`assign_entries`,
  `assign_assignments`), its cost with another (`assign_cost`), and all three are removed by
  `clear`.
- **assembler** (`Assembler`): turns a transcript's events into answer sets, emits those its
  selection keeps, and states the run's status. One assembler serves every solver. It holds the
  open answer set and at most one candidate. It takes in each event (`consume`), then the end of
  the transcript (`finish`), which emits the candidate still pending and gives the run's outcome.
- **open answer set**: an answer set that has begun and is not yet complete. An answer header
  opens one, and so does an entry line that no header announced, such as a brace line. It
  **completes** when the next event shows that nothing more belongs to it: the next opening, a
  conclusion, a statistic of the search or of optimisation, a postamble line, or the end of the
  transcript. It holds copies of its entry and assignment lines, since events only refer to their
  line. An entry line that opens one first completes the answer set before it, and is then copied
  and checked, so a malformed one is refused after that answer set is complete.
- **emit**: to pass a completed answer set to an **answer sink** (`AnswerSink`), which takes it
  (`accept`); the rendering sink renders it.
  The selection decides which answer sets are emitted, and when.
- **candidate**: the costed answer set with the best cost so far, not yet emitted.
- **best cost**: the best cost of the answer sets completed so far: the candidate's while one is
  pending, and then that of the settled answer sets.
- **restatement**: an answer set that no header announced, not settled, reported with a cost equal
  to the best cost, as WASP prints its optimum again. It replaces the candidate, so an answer set
  reported again with an equal cost is never emitted twice.
- **another optimum**: a numbered answer set, not settled, reported with a cost equal to the
  best cost. A numbered protocol shows a repeat by restarting its numbering, so this is a
  different answer set. The pending candidate, if there is one, and it are emitted, in that order,
  as settled answer sets. `clingo --opt-mode=optN --quiet=1` lists its optima this way.
- **settled answer set**: a reported answer set that the solver will neither supersede nor restate,
  so it is emitted as reported. Settled answer sets begin where clingo restarts its answer numbering
  to list every optimum, where an answer set of the DLV family completes without a cost after costs
  were reported, at zetesis's first answer set, since zetesis reports no answer set that it later
  supersedes, and at another optimum. Every answer set the solver reports after the first is
  settled too. The assembler marks the one that `event::SettledAnswersFollow` opens and each one of
  the DLV family, and recognises another optimum by its cost. It reads a later numbered answer set
  by its cost as well, to the same effect: an equal cost is another optimum, and a better or a
  worse one is refused.
- **proof of optimality**: the solver's proof of the run's optimum: `event::OptimumProven`, or
  `event::Satisfiable` followed by `event::SearchExhausted`, as clingcon proves its optimum. Settled
  answer sets and another optimum prove nothing.
- **selection** (`Selection`): which answer sets are emitted: *optimal* (`Selection::optimal`, the
  default) or *every reported* (`Selection::every_reported`, `-x`). The selection rules, and the
  refusals that protect them, apply only to the optimal selection.
- **conclusion**: what the solver concluded: `event::Satisfiable`, `event::Unsatisfiable`,
  `event::Unknown`, or `event::OptimumProven` when no conclusion came before it. zetesis's
  `Optimum proved; …` after `INCOMPLETE: …` is no conclusion. A **satisfiable conclusion**,
  `event::Satisfiable` or `event::OptimumProven` as the conclusion, with no answer set reported
  before it is refused as `unsupported_mode`.
- **status** (`Status`): what a transcript establishes about its run, stated at its end. It is the
  first of these that holds:
  - `Status::truncated`: the transcript ends inside an answer set's lines, after an answer header
    or `Assignment:` and before the line it announces;
  - `Status::unknown`: the solver stated that it reached no conclusion;
  - `Status::cut_short`: a statistic shows that the search was cut short;
  - `Status::no_conclusion`: the transcript ends without a conclusion;
  - `Status::optimality_unproven`: the run reported costs, and no proof of optimality came; a
    candidate still pending is emitted as the best found;
  - `Status::conclusive`: the solver stated its conclusion, and proved the optimum of a run that
    reported costs.

  A run is **conclusive** with `Status::conclusive`, and **inconclusive** otherwise.
- **outcome** (`Outcome`): a run's status and the number of answer sets emitted from it.
- **I/O failure** (`IoFailure`): a failure to read the input or to write the output, as its act
  (`act`, an `IoFailure::Act`: `read_input` or `write_output`) names, with the C library's error
  number that states why (`error_number`). It owns no memory, so a failure is stated without
  allocating. Its **description** (`describe`) is
  `cannot read the input` or `cannot write the output`, then `: ` and the reason the C library
  gives for the error number.
- **assembly failure** (`AssemblyFailure`): why assembly stopped: a line refusal kind, or a term
  refusal or an I/O failure of the answer sink.
- **term refusal** (`TermRefusal`): the refusal of the first shown term of an emitted answer set
  that the facts view cannot write, which names the term. Transcription refuses it as
  `ShownTermAsFact`.
- **view**: a function from an emitted answer set to bytes: *plain*, *facts* or *meta-model*. It
  writes each entry on its own line, in the order reported, then each assignment as the atom
  `clingcon_assignment(V,N)`, then the marker. Its **view options** (`ViewOptions`) are:
  - its **form** (`Form`): *plain* (`Form::plain`), each entry as the solver printed it, or *facts*
    (`Form::facts`, `-a`), each followed by `.`. A shown term cannot be written as a fact.
  - its **wrapping** (`Wrapping`): *none* (`Wrapping::none`), or the **meta-model**
    (`Wrapping::meta_model`, `-m`), which writes each entry E of the K-th answer set as
    `holds_in(E,K)`. In the meta-model of facts, a negated atom `-p` is written `neg(p)`, and a
    negative integer never is.
  - its **marker** (`Marker`): the line that ends each answer set, `::endmodel`, or `%%endmodel`
    for facts, *written* (`Marker::written`) or *omitted* (`Marker::omitted`, `-n`). The
    meta-model without facts writes none.
- **K**: the number of an emitted answer set, counting from 1.
- **render** (`render`): to append an emitted answer set's lines as a view writes them. An answer
  set that its view refuses appends nothing, and the term refusal names the term.
- **no-models line**: `*** no models found.`, or `%*** no models found.` for facts, which
  `render_no_models` appends for a conclusive run that emitted no answer set.
- **transcribe** (`transcribe`): to read a transcript from a byte source and write to a byte sink
  the answer sets the selection emits, as the view writes them: the streaming entry point. The
  first non-blank line picks the classifier, the blank lines before it are skipped, and every line
  from it on is classified and consumed. A conclusive run that emitted no answer set gets the
  no-models line. Before each read of its input, it writes the output rendered so far.
  Transcription stops at the first failure, and the output rendered before a refusal or a failure
  to read is still written.
- **options** (`Options`): how to transcribe: the solver, if one is named, the selection, and the
  view options.
- **report** (`Report`): what a transcription establishes: the run's outcome, and the solver whose
  classifier read the transcript, which none did if the transcript has no non-blank line.
- **failure** (`Failure`): why transcription stopped: a refusal, or an I/O failure, which belongs
  to no line.
- **rendering sink** (`RenderingSink`): the answer sink through which transcription renders each
  emitted answer set, numbering them from 1, and writes the rendered bytes once an I/O chunk of them
  has gathered, before each read of the input, and at the end.
- **flushing source** (`FlushingSource`): the byte source through which transcription reads its
  input. Before each read, it has the rendering sink write what it has gathered.
- **refusal** (`Refusal`): a typed statement that the input cannot be read, with line number, kind
  and excerpt. It is at the last line read, so a refusal raised at the end of the transcript, by
  its classifier's last event, the assembler's finish or an answer set emitted there, is at its
  last line. Its **excerpt** (`excerpt_of`) is the start of that line, or, for a shown term that
  cannot be written as a fact, of the term: at most 80 bytes (`excerpt_bytes`), ending at a UTF-8
  character boundary. Its kind (`RefusalKind`) is a **line refusal kind** (`LineRefusalKind`), a
  kind of line that mkatoms refuses to read, which the refusal's excerpt quotes, or a shown term
  that the facts view cannot write (`ShownTermAsFact`). The classifiers, the readers of entries,
  assignments and costs, and the assembler refuse with a line refusal kind. A kind's description
  (`describe`) is the phrase that a refusal's diagnostic gives for it. The kinds:
  - `unrecognised_input`: the transcript is not the output of a supported solver.
  - `contradicting_banner`: the transcript's first non-blank line is the banner of another solver
    than the one the options name.
  - `unrecognised_line`: a line that the solver's protocol does not allow where it stands.
  - `malformed_entry`: an entry line that is not well-formed terms joined by the solver's
    separator.
  - `malformed_assignment`: an assignment line that is not variables paired with integers.
  - `malformed_cost`: a cost whose weights or levels are not integers, or that repeats a level.
  - `cost_out_of_range`: a cost whose weight or level does not fit in 64 bits.
  - `cost_shape_changed`: a cost whose shape differs from that of the run's earlier costs.
  - `cost_worsened`: a cost worse than the best cost.
  - `better_after_settled`: a cost better than that of settled answer sets already emitted.
  - `unsupported_mode`: output of a solver mode that mkatoms does not read, such as multi-shot
    solving, consequence enumeration, or a quiet level that withholds clasp's cost line or entry
    line from some answer sets. Under the optimal selection, it also refuses optimisation
    that cannot be ranked: an optimum proven as the conclusion, or an optimisation statistic, in a
    run that reported no cost, a second cost for one answer set, and a run that did not optimise
    its costs.
  - `ShownTermAsFact`: a shown term under the facts view, which cannot write it as a fact. It is
    refused when its answer set is emitted, so an answer set never emitted is never refused for
    it.
- **known limit**: what mkatoms or its checks cannot do, which the project states rather than
  refuses or works around: a solver mode that nothing in its output tells from another, so that
  mkatoms reads it as the other, such as clasp's `--solve-limit`, read as stopped at its limit, and
  WASP's query mode, read as one answer set; or a limit of a tool or platform that the checks run
  on, such as g++ 16's LeakSanitizer on macOS arm64. The design's §5.4 states the modes, and the
  README's "Known limits" lists every one.
- **command line** (`CommandLine`): the arguments after the program's name, as
  `parse_command_line` reads them, one at a time, with a **command-line parser**
  (`CommandLineParser`): a request, and the options of the transcription it asks for. It follows
  GNU conventions. Its **command-line options** are **short options**, `-` and a letter, as in
  `-a`, which cluster, as in `-am`, and **long options** (`LongOption`), `--` and a name, as in
  `--facts`, which are never abbreviated. A **flag** (`Flag`) is a command-line option that takes no
  value, and its **setting** (`Setting`) is what it sets in the command line. `-s` and `--solver`
  take a solver name as their value: the rest of the cluster or else the next argument, as in
  `-swasp` and `-s wasp`, or what follows `=` or else the next argument, as in `--solver=wasp` and
  `--solver wasp`. `--` ends the command-line options. Any other argument is a **positional
  argument**, which mkatoms does not take, since it reads standard input only.
- **request** (`Request`): what a command line asks of mkatoms: to transcribe standard input
  (`Request::transcribe`), to print the usage (`Request::help`, `-h`), or to print the version text
  (`Request::version`, `-V`). Help is the request whatever else the command line gives; the version
  is the request only of a command line without a usage error.
- **usage error** (`UsageError`): a command line that mkatoms cannot read, with the message that
  says why: an unknown or abbreviated command-line option, a flag given a value, `--solver` without
  a solver name or with one that names no solver, or a positional argument. A command line's first
  usage error is the one reported.
- **usage** (`usage_text`): the synopsis of the command line and its command-line options, which
  `--help` prints.
- **version text** (`version_text`): `mkatoms 3.0.0`, the line that `--version` prints.
- **command** (`Command`, `run_command`): the program `mkatoms`, which answers a command line's
  request: it transcribes its input to its output, or prints the usage or the version text, then
  ends with a diagnostic, if one is due, and its exit status. `run_command` runs it on any byte
  source and sinks, and the program runs it on standard input, standard output and standard
  error.
- **diagnostic**: what mkatoms writes on standard error: a line of `mkatoms: ` and a message,
  followed, for a usage error alone, by the line `Try 'mkatoms --help'.`. The message states what
  an inconclusive run lacks, as its status states it; a refusal, as `line N: `, the description of
  its kind and, unless it is empty, `: ` and its excerpt, escaped; a usage error, quoting each
  argument it names escaped; an I/O failure, as its description; or exhausted memory, as
  `out of memory`, which is written without allocating.
- **escaped** (`mkatoms::escaped`, in `mkatoms/escaped.hpp`): text as a diagnostic quotes it, so
  that input can neither drive the terminal nor reorder how the text displays: printable ASCII, the
  backslash included, and each well-formed UTF-8 character at or above U+00A0 but a bidirectional
  formatting character as they are, and every other byte as `\xHH`, in lower-case hexadecimal, one
  escape per byte. A C1 control, such as U+0085, is two escapes; a **bidirectional formatting
  character** (U+061C, U+200E, U+200F, U+202A to U+202E, U+2066 to U+2069), which reorders how the
  text around it displays, is an escape per byte; and so is a malformed or cut-short character. A
  refusal's excerpt stays as the input had it; only its diagnostic escapes it.
- **continuation marker** (`continuation_marker`): the top two bits, 10, that mark a byte which
  continues a UTF-8 character (`continues_character`); the bits below it
  (`continuation_payload_bits`) hold part of the character's code point. A refusal's excerpt and
  the escaped form both read it.
- **exit status** (`ExitStatus`): how the command ends: `0` (`ExitStatus::success`) for a
  conclusive run, or for the usage or the version text printed; `1` (`ExitStatus::inconclusive`)
  for an inconclusive run; `2` (`ExitStatus::usage_error`); `3` (`ExitStatus::refused`), which
  says that any output written before the refusal must not be trusted; and `4`
  (`ExitStatus::resource_failure`) for a **resource failure**: a stream that cannot be read or
  written, or exhausted memory.
- **transcript shape** (`TranscriptShape`): the form of the clingo transcripts that the benchmarks
  generate to measure mkatoms: many answer sets of five atoms (`many-small`), one answer set of many
  atoms (`one-huge`), answer sets of long, escape-heavy strings (`strings`), or the improving answer
  sets of an optimisation (`optimisation`).
- **transcript generator** (`generate_transcript`): writes a clingo transcript of a transcript
  shape and a count to standard output; for any other command line, it writes its usage and fails.
- **stage benchmarks** (`stages_bench`): measure each stage of transcription, and transcription
  itself in memory on each transcript shape.
- **measurement script** (`bench/measure.sh`): given one build directory that holds mkatoms, mkatoms
  2.20, the stage benchmarks and the transcript generator, runs the stage benchmarks, then measures
  the time of mkatoms and of mkatoms 2.20 on a generated transcript of each shape that both write
  alike, and prints each one's throughput, in MB/s from hyperfine's mean time, and its peak memory.
  For any other command line, it writes its usage and fails before it creates anything.
- **allocation tests** (`mkatoms_allocation_tests`): the tests that count allocations, those of the
  diagnostic of exhausted memory and of the line reader's storage, in a program of their own whose
  operator new counts them. Their names begin `allocations: `, and ASan's check that memory is freed
  as it was allocated, which the sanitizer suites switch on, is off for them alone.
- **coverage run** (`tools/coverage.sh`, `pixi run coverage`): the suite run in a build instrumented
  for coverage (`MKATOMS_COVERAGE`), with every program it runs writing its profile, and llvm-cov's
  report of the lines and branches of `src`, `include`, `app`, `bench` and `fuzz` that ran. An
  unused function has a record only in the object of its own source file, so an inline function of
  a header that no program uses has none, and drops out of the coverage rather than counting as
  lines that never ran. The **coverage floor** (`tools/coverage_floor.py`) prints each file's line
  and branch coverage and the totals', and holds two floors: one that the totals must reach, and
  one that every file must reach, a file without branches reaching any floor of branches. Each is
  the measured figure rounded down, and is raised deliberately.
- **CRAP score** (`tools/crap.py`, `pixi run crap`): a function's complexity squared, times the cube
  of the fraction of its lines that did not run, plus its complexity, where its complexity is
  lizard's modified cyclomatic complexity. Every function outside the tests scores below 10.
- **duplication check** (`pixi run dup`): PMD's copy-paste detector over `src`, `include`, `app`,
  `bench` and `fuzz`. It fails on any block of 40 tokens or more, about five lines of this code,
  found more than once.
- **mutant**: a small change that Mull's compiler plugin makes to the library's or the command's
  own code, such as `<` made `<=`, which a run of the suite switches on alone. A test **kills** a
  mutant by failing while it is on; a mutant that no test kills **survives**. An **equivalent
  mutant** changes nothing that mkatoms does, so no test can kill it.
  `tests/mutation-equivalents.txt` lists each, as its file, line, column and mutator, with why.
- **mutation run** (`tools/mutate.sh`, `pixi run mutate`): each test program, built with every
  mutant by the mutation preset (`clang-libcxx-mutation`), run once for each mutant, without the
  scaling tripwire and stopping at its first failing test. A mutant survives when no program kills
  it, and the run writes the survivors to `mutants.txt` in the preset's build directory, and every
  message of Mull's but the lines of its progress bars (`tools/without_progress_bars.py`). It fails
  unless the survivors are the listed equivalent mutants, as `tools/equivalent_mutants.py` reads
  Mull's report of the run. The preset builds with Homebrew's clang, whose LLVM the plugin links
  (`MKATOMS_MULL_PLUGIN`), and its configure fails unless that clang is 23.1 and the plugin is in
  place; `tools/fetch-mull.sh` (`pixi run fetch-mull`) unpacks Mull's runner and its plugin for
  LLVM 23 into the environment, each checked against its SHA-256.
- **development build** (`MKATOMS_DEVELOPMENT`): a build with the development option, which every
  preset switches on: the warnings that `cmake/warnings.cmake` names, all fatal, every one of
  clang's but the exclusions named there and a set of g++'s; the g++ 16.2 check; and the tests, the
  benchmarks, the fuzz target and mkatoms 2.20, with their downloads. Configuring the clang debug
  preset also makes `build/compile_commands.json`, which the editor reads, a link to its compilation
  database (`MKATOMS_LINK_COMPILATION_DATABASE`, an option of development builds alone).
- **warnings check** (`tools/warnings.sh`, `pixi run warnings`): configures every preset that the
  machine offers, each in an empty build directory, and builds every target of its default build
  and, where it is defined, the lifetime check. The warnings check fails on any line of CMake's, the
  compiler's or the linker's output that warns, or on a build that fails. The **lifetime check**
  (`lifetime_bound_check`) compiles values that refer to an answer set or a cost after it ends,
  under clang's `-verify`.
- **seed run** (`pixi run fuzz-seeds`): the fuzz target run once on each of its seeds, without
  fuzzing.
- **gate** (`tools/gate.sh`, `pixi run gate`): runs every check, the cheap ones first, then lists
  those that passed: the format check, the duplication check, the tools' lint, types and tests,
  clang-tidy, both suites and both sanitizer suites, the plain build, the README check, the seed
  run, the coverage floor, the CRAP scores, the warnings check and, on macOS arm64, Mull's fetch
  first and the mutation run last. It stops at the first check that fails, and its exit status is
  the verdict.
- **format check** (`tools/format.sh`, `pixi run format-check`): clang-format over every C++ file
  that git tracks or would track, failing on a file whose layout differs; `pixi run format`
  applies the layout. It fails if git fails or lists no file.
- **plain build** (`tools/plain-build.sh`, `pixi run plain-build`): mkatoms built and installed
  with `cmake -B`, `cmake --build` and `cmake --install` alone, without the development option:
  the compiler's default warnings, any compiler, no tests and no downloads, and the command
  alone installed, as `bin/mkatoms`. Given no build type, under a generator of one configuration,
  it builds Release. The script makes one in a scratch directory with the system compiler and a
  cleared environment, fails if its configure fetched anything or it installed another
  configuration than Release, and runs the recorded-case check on the mkatoms it installs.
- **recorded case**: a case of `tests/transcripts`, a directory of its own under the directory of
  its solver or of `synthetic`, as in `clingo/optn`, that holds a transcript (`output.txt`) and the
  output (`expected-optimal.txt`, `expected-all.txt`) and status (`expected-status`,
  `expected-status-all`) that mkatoms gives it under each selection, with its solver named where it
  has one. A case whose reading by recognition, with no solver named, differs from that reading also
  holds the status of its reading by recognition under each selection (`expected-status-recognised`,
  `expected-status-all-recognised`) and, where that reading writes any, its output
  (`expected-optimal-recognised.txt`, `expected-all-recognised.txt`). A case that a solver printed
  also holds the program (`program.lp`) and the solver command that solved it (`command`); a
  **synthetic case**, under `synthetic`, is written by hand and holds neither.
- **recorded-case check** (`tools/check-recorded-cases.sh`): runs a given mkatoms on the
  transcript of every case under `tests/transcripts`, under each selection, naming the case's
  solver, or by recognition for a synthetic case. It fails unless each run writes the case's
  expected output, exits with the status that the case's status calls for, and begins its
  diagnostic as that status calls for: a refusal's with its line and the description of its kind,
  an inconclusive run's with what the run lacks, and a conclusive run's with nothing. For any
  other command line, it writes its usage and fails.
- **README check** (`tools/readme_examples.py`, `pixi run readme-examples`): runs every example of
  the README, on the mkatoms of the clang debug build, and fails on any difference between what an
  example writes and what the README shows. Each **fenced block** (`FencedBlock`), opened by three
  backticks at the start of a line, is read as a **block** (`Block`) of one of these kinds, and a
  fenced block of any other kind fails the check:
  - a **session**, a `console` block, which holds commands typed after `$ `, each followed by what
    it writes, its output and diagnostics in turn; `echo $?` writes the exit status of the command
    before it. A command runs `mkatoms`, `cmake` or a program at a path in the workspace, with no
    environment but a home directory and the system's search path; a program that does not exist
    writes its name and why and exits 127, and one that exists but cannot be executed, a script
    whose interpreter is missing among them, writes its name, that it cannot be executed, and why,
    and exits 126. A **pipeline** pipes a solver command into that program, which reads the
    transcript of the recorded case linked last before its session, in a heading as in other text;
    the case must record that solver command.
  - a **listing**, a block whose paragraph before it is a file's name in code font and a colon,
    and nothing else. It shows a file of the recorded case linked last before it, which must hold
    the listing, or, in the section "Use as a library", a file of the library consumer.
  - the consumer's build, the `sh` block of that section, each line of which is a command that
    must succeed;
  - the **install block**, the `sh` block of the section "Installation", whose commands must be
    those that the plain build's script (`tools/plain-build.sh`) runs, but for their build
    directory, their prefix and the plain build's parallel jobs;
  - a block that the README shows and the check never runs: the `sh` block of "Development" and the
    `text` block of "Layout".

  Every command runs in the **workspace**, a scratch directory that holds the consumer's files and
  the source tree, as `mkatoms`. A consumer's file and a program's path must lie in the workspace
  itself, and not through the source tree. The check fails unless the README shows an install block,
  and its library section lists, builds and runs the consumer. It fails, at its line, on a line
  outside the fenced blocks, or a cell of a table row that an unescaped `|` divides it into, whose
  text begins with `$ `, three backticks, `~~~` or `<` once its indentation, block quotes' `>` and
  list items' markers (`-`, `*` or `+`, or digits and `.` or `)`, before a space or a tab) are set
  aside, as often as they occur; on a fenced block whose closing fence is indented; on a mention of
  `tests/transcripts`, in a heading, a link's title or a reference definition as elsewhere, other
  than a link written `[text](target)` to it or to a recorded case; on a command that runs for more
  than 600 seconds; and on a line of the README, a recorded case's file or a session's output that
  is not UTF-8. An **example** is what the check runs: a command of a session or of the consumer's
  build, a listing, or the install block. A **halt** (`Halt`) is what stops the check: README text
  that it cannot read, an example that it cannot run, or a README that lacks an example it must
  show, its install block or its consumer's listing, build or run; with the line it stands on, if it
  has one, and why. Each difference found before a halt is reported with it. The **example count**
  (`example_count`) is how many examples ran to their end: all of them, or those before the halt,
  none if the check halted before it ran one. When every example runs as the README shows, the check
  prints it.
- **transcript recorder** (`tools/record-transcripts.sh`): records the transcript of every case
  under `tests/transcripts` that has a command. It runs the command in the case's directory and
  keeps what the command prints on standard output, whatever status it exits with, as the case's
  `output.txt`, and discards what it writes to standard error. A recording that is interrupted, or
  whose command prints nothing, fails and leaves the case's transcript as it was. Where it finds no
  case with a command, as when it is run through a link from outside its tree, it fails with a
  message.
- **input header** (`input_header`): the bytes that begin each input of the fuzz target,
  `input_header_bytes` of them, before its transcript: the options byte, then the read-size byte.
- **options byte** (`options_selected_by`): the input header's first byte. Its four low bits select
  the selection, the form, the wrapping and the marker; its four high bits name the solvers of the
  solver table in turn, clingo, clingcon, zetesis, dlv and wasp, and any number past the last
  selects recognition.
- **read-size byte** (`read_size_selected_by`): the input header's second byte: the size of each
  read of the transcript, from 1 to 255 bytes, or an I/O chunk for 0.
