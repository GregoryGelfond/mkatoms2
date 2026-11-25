#ifndef MKATOMS_CLASSIFIER_HPP
#define MKATOMS_CLASSIFIER_HPP

#include "clingcon_lines.hpp"
#include "clingo_lines.hpp"
#include "dlv_lines.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"
#include "mkatoms/solver.hpp"
#include "wasp_lines.hpp"
#include "zetesis_lines.hpp"

#include <expected>
#include <optional>
#include <string_view>
#include <variant>

namespace mkatoms {

// Classifies the lines of a solver's transcript with that solver's classifier.
class Classifier {
  public:
    // Classifies the lines of a transcript of solver.
    explicit Classifier(Solver solver);

    // Returns the solver whose lines this classifier reads.
    [[nodiscard]] Solver solver() const noexcept;

    // Returns a line's event or refuses a misplaced line; Entries and Assignments view the line.
    [[nodiscard]] std::expected<Event, RefusalKind> classify(std::string_view line);

    // Returns the event the end of the transcript gives, if it gives one.
    [[nodiscard]] std::optional<Event> finish() const noexcept;

  private:
    // The classifier of each solver's lines.
    using Lines = std::variant<ClingoLines, ClingconLines, ZetesisLines, DlvLines, WaspLines>;

    // Returns the classifier of a solver's lines, before it has read any.
    static Lines lines_of(Solver solver) noexcept;

    Lines lines_;
};

} // namespace mkatoms

#endif // MKATOMS_CLASSIFIER_HPP
