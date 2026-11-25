#ifndef MKATOMS_CLASSIFIER_HPP
#define MKATOMS_CLASSIFIER_HPP

#include "classify/clingcon_lines.hpp"
#include "classify/clingo_lines.hpp"
#include "classify/dlv_lines.hpp"
#include "classify/wasp_lines.hpp"
#include "classify/zetesis_lines.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"
#include "mkatoms/solver.hpp"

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

    // Returns the event a line gives, or refuses a line the solver does not print where it stands.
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
