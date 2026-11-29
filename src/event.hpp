#ifndef MKATOMS_EVENT_HPP
#define MKATOMS_EVENT_HPP

#include "cost.hpp"
#include "entry.hpp"

#include <cstdint>
#include <string_view>
#include <variant>

namespace mkatoms {

// What a classified line cues when it carries nothing else.
enum class Cue : std::uint8_t {
    skipped,                // a line that changes nothing, such as a preamble line or a bound line
    answer_begins,          // the start of the next answer set the solver reports
    settled_answers_follow, // the start of the first settled answer set; all after it are settled
    assignments_follow,     // the header announcing that an assignment line comes next
    optimum_proven,         // the solver's statement that it has proven the optimum
    satisfiable,            // the conclusion that the program has an answer set
    unsatisfiable,          // the conclusion that the program has no answer set
    unknown,                // the solver's statement that it reached no conclusion
    search_exhausted,       // a statistic showing that the search completed
    search_cut_short,       // a statistic showing the search stopped short of any requested limit
    optimisation_reported,  // a cost statistic in the postamble
    costs_not_optimised,    // a statistic showing that the run did not optimise its costs
};

} // namespace mkatoms

namespace mkatoms::event {

// An answer set's entry line, with the separator its solver uses.
struct Entries {
    std::string_view line;
    Separator separator;

    friend bool operator==(const Entries &, const Entries &) = default;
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

} // namespace mkatoms::event

namespace mkatoms {

// A classified line: its cue, or the entry line, the assignment line or the cost it carries.
using Event = std::variant<Cue, event::Entries, event::Assignments, event::CostReported>;

// Whether an event is a given cue.
[[nodiscard]] inline bool is_cue(const Event &event, Cue cue) noexcept {
    const Cue *const held = std::get_if<Cue>(&event);
    return held != nullptr && *held == cue;
}

} // namespace mkatoms

#endif // MKATOMS_EVENT_HPP
