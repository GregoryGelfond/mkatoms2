#ifndef MKATOMS_SOLVERS_HPP
#define MKATOMS_SOLVERS_HPP

#include "brace_lines.hpp"
#include "clasp_lines.hpp"
#include "classification.hpp"
#include "event.hpp"
#include "zetesis_lines.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <variant>

namespace mkatoms {

// The solvers whose output mkatoms reads.
enum class Solver : std::uint8_t { clingo, clingcon, zetesis, dlv, wasp };

// The classifier of a protocol's lines: clasp's, zetesis's or the brace lines.
using Lines = std::variant<ClaspLines, ZetesisLines, BraceLines>;

// A solver that mkatoms reads: its name on the command line, the start of its banner, which its
// version follows, and the protocol it prints, as its classifier stands before reading a line.
struct SolverRow {
    Solver solver;
    std::string_view name;
    std::string_view banner_prefix;
    Lines protocol;
};

// Returns a row for each solver that mkatoms reads, in the order of their enumerators.
[[nodiscard]] std::span<const SolverRow> solver_table() noexcept;

// Returns a solver's row.
[[nodiscard]] const SolverRow &row_of(Solver solver) noexcept;

// Returns the solver that a name names, if it names one.
[[nodiscard]] std::optional<Solver> solver_named(std::string_view name) noexcept;

// Returns the solver whose banner a line is, if it is any solver's: its banner prefix, then
// digits, a dot and digits.
[[nodiscard]] std::optional<Solver> solver_of_banner(std::string_view line) noexcept;

// Returns the solver whose transcript a first non-blank line begins, if it begins one.
[[nodiscard]] std::optional<Solver> recognise(std::string_view line) noexcept;

// Classifies the lines of a solver's transcript with the classifier of the protocol it prints.
class Classifier {
  public:
    // Classifies the lines of a transcript of solver.
    explicit Classifier(Solver solver);

    // Returns a line's event or refuses a misplaced line; an Entries or Assignments event refers
    // to the line.
    [[nodiscard]] Classification classify(std::string_view line);

    // Returns the event the end of the transcript gives, if it gives one.
    [[nodiscard]] std::optional<Event> finish() const noexcept;

  private:
    // Whether the transcript's first non-blank line, the only one that may be a banner, was read.
    enum class FirstNonBlankLine : std::uint8_t { unread, read };

    Lines lines_; // its protocol's classifier, as the lines read so far leave it
    FirstNonBlankLine first_non_blank_line_ = FirstNonBlankLine::unread;
};

} // namespace mkatoms

#endif // MKATOMS_SOLVERS_HPP
