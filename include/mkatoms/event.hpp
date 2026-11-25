#ifndef MKATOMS_EVENT_HPP
#define MKATOMS_EVENT_HPP

#include "mkatoms/cost.hpp"
#include "mkatoms/entry.hpp"

#include <string_view>
#include <variant>

namespace mkatoms::event {

// A line of the preamble, such as the solver's banner.
struct Preamble {
    friend bool operator==(const Preamble &, const Preamble &) = default;
};

// An informational protocol line, such as clasp's Progression or WASP's bound lines.
struct Ignorable {
    friend bool operator==(const Ignorable &, const Ignorable &) = default;
};

// The start of the next answer set the solver reports.
struct AnswerBegins {
    friend bool operator==(const AnswerBegins &, const AnswerBegins &) = default;
};

// The start of the first settled answer set; every answer set reported after it is settled too.
struct SettledAnswersFollow {
    friend bool operator==(const SettledAnswersFollow &, const SettledAnswersFollow &) = default;
};

// An answer set's entry line, with the separator its solver uses.
struct Entries {
    std::string_view line;
    Separator separator;

    friend bool operator==(const Entries &, const Entries &) = default;
};

// The header announcing that an assignment line comes next.
struct AssignmentsFollow {
    friend bool operator==(const AssignmentsFollow &, const AssignmentsFollow &) = default;
};

// An answer set's assignment line.
struct Assignments {
    std::string_view line;

    friend bool operator==(const Assignments &, const Assignments &) = default;
};

// The cost of the answer set just reported.
struct CostReported {
    Cost cost;

    friend bool operator==(const CostReported &, const CostReported &) = default;
};

// The solver's statement that it has proven the optimum.
struct OptimumProven {
    friend bool operator==(const OptimumProven &, const OptimumProven &) = default;
};

// The conclusion that the program has an answer set.
struct Satisfiable {
    friend bool operator==(const Satisfiable &, const Satisfiable &) = default;
};

// The conclusion that the program has no answer set.
struct Unsatisfiable {
    friend bool operator==(const Unsatisfiable &, const Unsatisfiable &) = default;
};

// The solver's statement that it reached no conclusion.
struct Unknown {
    friend bool operator==(const Unknown &, const Unknown &) = default;
};

// A statistic showing that the search completed.
struct SearchExhausted {
    friend bool operator==(const SearchExhausted &, const SearchExhausted &) = default;
};

// A statistic showing that the search stopped at the requested number of answer sets.
struct SearchStoppedAtLimit {
    friend bool operator==(const SearchStoppedAtLimit &, const SearchStoppedAtLimit &) = default;
};

// A statistic showing that the search stopped before completing, short of any requested limit.
struct SearchCutShort {
    friend bool operator==(const SearchCutShort &, const SearchCutShort &) = default;
};

// A cost statistic in the postamble.
struct OptimisationReported {
    friend bool operator==(const OptimisationReported &, const OptimisationReported &) = default;
};

// A statistic showing that the run did not optimise its costs.
struct CostsNotOptimised {
    friend bool operator==(const CostsNotOptimised &, const CostsNotOptimised &) = default;
};

// A line after the conclusion that does not change the run's meaning.
struct Postamble {
    friend bool operator==(const Postamble &, const Postamble &) = default;
};

} // namespace mkatoms::event

namespace mkatoms {

// A classified line.
using Event =
    std::variant<event::Preamble, event::Ignorable, event::AnswerBegins,
                 event::SettledAnswersFollow, event::Entries, event::AssignmentsFollow,
                 event::Assignments, event::CostReported, event::OptimumProven, event::Satisfiable,
                 event::Unsatisfiable, event::Unknown, event::SearchExhausted,
                 event::SearchStoppedAtLimit, event::SearchCutShort, event::OptimisationReported,
                 event::CostsNotOptimised, event::Postamble>;

} // namespace mkatoms

#endif // MKATOMS_EVENT_HPP
