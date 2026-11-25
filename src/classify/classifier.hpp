#ifndef MKATOMS_CLASSIFIER_HPP
#define MKATOMS_CLASSIFIER_HPP

#include "brace_lines.hpp"
#include "clasp_lines.hpp"
#include "classification.hpp"
#include "clingcon_lines.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/solver.hpp"
#include "zetesis_lines.hpp"

#include <cstdint>
#include <optional>
#include <string_view>
#include <variant>

namespace mkatoms {

// Returns the solver whose banner a line is, if it is any solver's banner.
[[nodiscard]] std::optional<Solver> solver_of_banner(std::string_view line) noexcept;

// Classifies the lines of a solver's transcript with the classifier of the protocol it prints.
class Classifier {
  public:
    // Classifies the lines of a transcript of solver.
    explicit Classifier(Solver solver);

    // Returns the solver whose lines this classifier reads.
    [[nodiscard]] Solver solver() const noexcept;

    // Returns a line's event or refuses a misplaced line; Entries and Assignments view the line.
    [[nodiscard]] Classification classify(std::string_view line);

    // Returns the event the end of the transcript gives, if it gives one.
    [[nodiscard]] std::optional<Event> finish() const noexcept;

  private:
    // The classifier of each protocol: clasp's, which clingo prints, clingcon's, zetesis's, or the
    // brace lines that DLV 2 and WASP print.
    using Lines = std::variant<ClaspLines, ClingconLines, ZetesisLines, BraceLines>;

    // Whether the transcript's first non-blank line, the only one that may be a banner, was read.
    enum class FirstNonBlankLine : std::uint8_t { unread, read };

    // Returns the classifier of the protocol a solver prints, before it has read any line.
    static Lines lines_of(Solver solver) noexcept;

    Solver solver_;
    Lines lines_;
    FirstNonBlankLine first_non_blank_line_ = FirstNonBlankLine::unread;
};

} // namespace mkatoms

#endif // MKATOMS_CLASSIFIER_HPP
