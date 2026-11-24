# Vocabulary

The registry of the names mkatoms uses: one concept, one name.

- **transcript**: the solver output read on standard input.
- **line**: one line of the transcript, with its terminator (`\n` or `\r\n`) removed.
- **classifier**: a solver's map from lines to events.
- **event**: a classified line, one of:
  - `event::Preamble`: a line before the first answer set or conclusion, such as the solver's
    banner.
  - `event::Ignorable`: an informational protocol line, such as clasp's `Progression` or WASP's
    bound lines.
  - `event::AnswerBegins`: the start of the next answer set the solver reports.
  - `event::ReenumerationBegins`: the start of a re-enumeration, in which the solver reports its
    optima again after proving the optimum.
  - `event::Entries`: an answer set's line of entries, with the separator its solver uses.
  - `event::AssignmentsFollow`: the header announcing that an assignments line comes next.
  - `event::Assignments`: an answer set's line of assignments.
  - `event::CostReported`: the cost of the answer set just reported.
  - `event::OptimumProven`: the solver's statement that it has proven the optimum, such as
    `OPTIMUM FOUND`.
  - `event::Satisfiable`: the conclusion that the program has an answer set.
  - `event::Unsatisfiable`: the conclusion that the program has no answer set.
  - `event::Unknown`: the solver's statement that it reached no conclusion.
  - `event::SearchExhausted`: a statistic showing that the search ran to completion.
  - `event::SearchStoppedAtLimit`: a statistic showing that the search stopped at the requested
    number of answer sets.
  - `event::SearchCutShort`: a statistic showing that the search was interrupted or ran out of
    time.
  - `event::OptimisationReported`: a cost statistic in the postamble.
  - `event::Postamble`: a line after the conclusion that does not change the run's meaning.
- **entry**: one element of an answer-set line, either an atom or a shown term, validated on input.
  - **atom**: a symbolic constant or a function term, optionally strongly negated with a leading
    `-`.
  - **shown term**: any other ground term, such as an integer, a string, a tuple, `#inf` or `#sup`.
- **assignment**: a clingcon variable and its integer value.
- **cost**: weights by priority. clingo's is positional; the DLV family's is level-tagged.
- **answer set**: entries, plus assignments where the solver prints them, plus a cost where
  reported.
- **candidate**: the costed answer set with the best cost so far, not yet emitted.
- **selection**: which answer sets are emitted: *optimal* (the default) or *every reported* (`-x`).
- **conclusion**: what the solver concluded.
- **view**: a function from an emitted answer set to bytes: *plain*, *facts* or *meta-model*.
- **refusal**: a typed statement that the input cannot be read, with line number, kind and excerpt.
