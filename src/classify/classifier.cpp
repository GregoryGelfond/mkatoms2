#include "classifier.hpp"

#include "clingcon_lines.hpp"
#include "clingo_lines.hpp"
#include "dlv_lines.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"
#include "mkatoms/solver.hpp"
#include "wasp_lines.hpp"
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

// Returns the solver whose lines clingo's classifier reads.
constexpr Solver solver_of(const ClingoLines & /*lines*/) noexcept { return Solver::clingo; }

// Returns the solver whose lines clingcon's classifier reads.
constexpr Solver solver_of(const ClingconLines & /*lines*/) noexcept { return Solver::clingcon; }

// Returns the solver whose lines zetesis's classifier reads.
constexpr Solver solver_of(const ZetesisLines & /*lines*/) noexcept { return Solver::zetesis; }

// Returns the solver whose lines DLV 2's classifier reads.
constexpr Solver solver_of(const DlvLines & /*lines*/) noexcept { return Solver::dlv; }

// Returns the solver whose lines WASP's classifier reads.
constexpr Solver solver_of(const WaspLines & /*lines*/) noexcept { return Solver::wasp; }

// A solver and the test of whether a line is its banner.
struct Banner {
    bool (*is_banner)(std::string_view line) noexcept;
    Solver solver;
};

// Each solver's banner, as its classifier spells it.
constexpr std::array banners{
    Banner{ClingoLines::is_banner, Solver::clingo},
    Banner{ClingconLines::is_banner, Solver::clingcon},
    Banner{ZetesisLines::is_banner, Solver::zetesis},
    Banner{DlvLines::is_banner, Solver::dlv},
    Banner{WaspLines::is_banner, Solver::wasp},
};

} // namespace

std::optional<Solver> solver_of_banner(std::string_view line) noexcept {
    const auto found = std::ranges::find_if(
        banners, [line](const Banner &banner) { return banner.is_banner(line); });
    if (found == banners.end()) {
        return std::nullopt;
    }
    return found->solver;
}

Classifier::Classifier(Solver solver) : lines_{lines_of(solver)} {}

Solver Classifier::solver() const noexcept {
    return std::visit([](const auto &lines) { return solver_of(lines); }, lines_);
}

std::expected<Event, LineRefusalKind> Classifier::classify(std::string_view line) {
    if (first_non_blank_line_ == FirstNonBlankLine::read && solver_of_banner(line)) {
        return std::unexpected(LineRefusalKind::unsupported_mode);
    }
    if (!line.empty()) {
        first_non_blank_line_ = FirstNonBlankLine::read;
    }
    return std::visit([line](auto &lines) { return lines.classify(line); }, lines_);
}

std::optional<Event> Classifier::finish() const noexcept {
    return std::visit([](const auto &lines) { return lines.finish(); }, lines_);
}

Classifier::Lines Classifier::lines_of(Solver solver) noexcept {
    switch (solver) {
    case Solver::clingo:
        return ClingoLines{};
    case Solver::clingcon:
        return ClingconLines{};
    case Solver::zetesis:
        return ZetesisLines{};
    case Solver::dlv:
        return DlvLines{};
    case Solver::wasp:
        return WaspLines{};
    }
    std::unreachable();
}

} // namespace mkatoms
