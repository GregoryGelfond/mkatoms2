#include "classifier.hpp"

#include "brace_lines.hpp"
#include "clasp_lines.hpp"
#include "classification.hpp"
#include "clingcon_lines.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"
#include "mkatoms/solver.hpp"
#include "solver_table.hpp"
#include "zetesis_lines.hpp"

#include <expected>
#include <optional>
#include <string_view>
#include <utility>
#include <variant>

namespace mkatoms {

Classifier::Classifier(Solver solver)
    : solver_{solver}, lines_{lines_of(row_of(solver).protocol)} {}

Solver Classifier::solver() const noexcept { return solver_; }

Classification Classifier::classify(std::string_view line) {
    if (first_non_blank_line_ == FirstNonBlankLine::read && solver_of_banner(line)) {
        return std::unexpected(LineRefusalKind::unsupported_mode);
    }
    if (!line.empty()) {
        first_non_blank_line_ = FirstNonBlankLine::read;
    }
    return std::visit([line](auto &lines) { return lines.classify(line); }, lines_);
}

// NOLINTNEXTLINE(bugprone-exception-escape): lines_ is never valueless, so std::visit cannot throw
std::optional<Event> Classifier::finish() const noexcept {
    return std::visit([](const auto &lines) { return lines.finish(); }, lines_);
}

Classifier::Lines Classifier::lines_of(Protocol protocol) noexcept {
    switch (protocol) {
    case Protocol::clasp:
        return ClaspLines{};
    case Protocol::clingcon:
        return ClingconLines{};
    case Protocol::zetesis:
        return ZetesisLines{};
    case Protocol::brace:
        return BraceLines{};
    }
    std::unreachable();
}

} // namespace mkatoms
