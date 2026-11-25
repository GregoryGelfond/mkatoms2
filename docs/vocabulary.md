# Vocabulary

The registry of the names mkatoms uses: one concept, one name.

- **transcript**: the solver output read on standard input.
- **line**: one line of the transcript, with its terminator (`\n` or `\r\n`) removed.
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
  DLV 2 and WASP. Its **solver name** names it on the command line: `clingo`, `clingcon`,
  `zetesis`, `dlv` or `wasp`.
- **recognition**: naming the solver from a transcript's first non-blank line: by its banner,
  or, without a preamble, by its family's first protocol line. An answer header that states its
  time, as clasp prints it, is read as clingcon, whose lines include all of clingo's. One without
  a time, as zetesis prints it, is not recognised, since clasp and zetesis settle answer sets
  differently. A brace line is read as DLV 2.
- **classifier**: a solver's map from lines to events. A `Classifier` holds the classifier of the
  solver it was made for.
- **event**: a classified line, one of:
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
  after the answer header, even when empty; the DLV family prints it between braces, as in
  `{a, b}`.
- **brace line**: an entry line between braces, as the DLV family prints it, such as `{a, b}`.
- **assignment line**: the line that lists an answer set's clingcon assignments, after the header
  `Assignment:`, even when empty.
- **element**: one of the entries or assignments that a line lists, joined by its separator.
- **separator** (`Separator`): the text between the elements of a line. An entry line uses one
  space in the clingo family (`Separator::space`) and `, ` in the DLV family
  (`Separator::comma_space`); an assignment line uses one space.
- **assignment** (`Assignment`): a clingcon variable, which is a term, and its integer value,
  printed `x=1`. An assignment line separates them with single spaces.
- **cost** (`Cost`): weights by priority, compared from the highest priority down, a lower cost
  being better. clingo's is positional, as in `Optimization: 1 0`, highest priority first; the
  DLV family's tags each weight with its level, as in `COST 1@2 0@1`, a higher level being a
  higher priority. A cost's **shape** is its levels, if it is levelled, or its number of weights,
  if it is positional. Costs of one shape compare by their weights; costs of different shapes are
  unordered.
- **answer set** (`AnswerSet`): entries, plus assignments where the solver prints them, plus a cost
  where reported. It owns the text its entries and assignments view, so it can be copied, moved
  and reused.
- **candidate**: the costed answer set with the best cost so far, not yet emitted.
- **settled answer set**: a reported answer set that the solver will neither supersede nor restate,
  so it is emitted as reported. Settled answer sets begin where clingo restarts its answer numbering
  to list every optimum, where an answer set of the DLV family completes without a cost after costs
  were reported, and at zetesis's first answer set, since zetesis reports no answer set that it
  later supersedes.
- **selection**: which answer sets are emitted: *optimal* (the default) or *every reported* (`-x`).
- **conclusion**: what the solver concluded.
- **view**: a function from an emitted answer set to bytes: *plain*, *facts* or *meta-model*.
- **refusal** (`Refusal`): a typed statement that the input cannot be read, with line number, kind
  and excerpt. Its kinds (`RefusalKind`):
  - `unrecognised_input`: the transcript is not the output of a supported solver.
  - `unrecognised_line`: a line that the solver's protocol does not allow where it stands.
  - `malformed_entry`: an entry line that is not well-formed terms joined by the solver's
    separator.
  - `malformed_assignment`: an assignment line that is not variables paired with integers.
  - `malformed_cost`: a cost whose weights or levels are not integers, or that repeats a level.
  - `cost_out_of_range`: a cost whose weight or level does not fit in 64 bits.
  - `cost_shape_changed`: a cost whose shape differs from that of the run's earlier costs.
  - `cost_worsened`: a cost worse than the candidate's.
  - `better_after_settled`: a cost better than that of settled answer sets already emitted.
  - `unsupported_mode`: output of a solver mode that mkatoms does not read, such as multi-shot
    solving or consequence enumeration.
  - `shown_term_as_fact`: a shown term under the facts view, which cannot write it as a fact.
