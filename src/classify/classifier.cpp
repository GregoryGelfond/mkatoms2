#include "classifier.hpp"

#include "brace_lines.hpp"
#include "clasp_lines.hpp"
#include "classification.hpp"
#include "clingcon_lines.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"
#include "mkatoms/solver.hpp"
#include "zetesis_lines.hpp"

#include <algorithm>
#include <array>
#include <expected>
#include <optional>
#include <string_view>
#include <utility>
#include <variant>

namespace mkatoms {

namespace {

// A solver and the test of whether a line is its banner.
struct Banner {
    bool (*is_banner)(std::string_view line) noexcept;
    Solver solver;
};

// Each solver's banner: clasp's with clingo's or clingcon's name, zetesis's, or the DLV family's
// with DLV 2's or WASP's prefix.
constexpr std::array banners{
    Banner{
        .is_banner = [](std::string_view line) noexcept { return is_clasp_banner(line, "clingo"); },
        .solver = Solver::clingo},
    Banner{.is_banner =
               [](std::string_view line) noexcept { return is_clasp_banner(line, "clingcon"); },
           .solver = Solver::clingcon},
    Banner{.is_banner = is_zetesis_banner, .solver = Solver::zetesis},
    Banner{
        .is_banner = [](std::string_view line) noexcept { return is_brace_banner(line, "DLV "); },
        .solver = Solver::dlv},
    Banner{
        .is_banner = [](std::string_view line) noexcept { return is_brace_banner(line, "WASP "); },
        .solver = Solver::wasp},
};

} // namespace

std::optional<Solver> solver_of_banner(std::string_view line) noexcept {
    const auto *const found = std::ranges::find_if(
        banners, [line](const Banner &banner) { return banner.is_banner(line); });
    if (found == banners.end()) {
        return std::nullopt;
    }
    return found->solver;
}

Classifier::Classifier(Solver solver) : solver_{solver}, lines_{lines_of(solver)} {}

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

std::optional<Event> Classifier::finish() const noexcept {
    if (const auto *const brace = std::get_if<BraceLines>(&lines_)) {
        return brace->finish();
    }
    return std::nullopt;
}

Classifier::Lines Classifier::lines_of(Solver solver) noexcept {
    switch (solver) {
    case Solver::clingo:
        return ClaspLines{};
    case Solver::clingcon:
        return ClingconLines{};
    case Solver::zetesis:
        return ZetesisLines{};
    case Solver::dlv:
    case Solver::wasp:
        return BraceLines{};
    }
    std::unreachable();
}

} // namespace mkatoms
