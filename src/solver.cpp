#include "mkatoms/solver.hpp"

#include "classify/brace_lines.hpp"
#include "classify/clingcon_lines.hpp"
#include "classify/clingo_family.hpp"
#include "classify/clingo_lines.hpp"
#include "classify/dlv_lines.hpp"
#include "classify/wasp_lines.hpp"
#include "classify/zetesis_lines.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string_view>
#include <utility>

namespace mkatoms {

namespace {

// The solvers whose output mkatoms reads, in the order Solver lists them.
constexpr std::array solvers{Solver::clingo, Solver::clingcon, Solver::zetesis, Solver::dlv,
                             Solver::wasp};

// A test of a transcript's first line, and the solver whose transcript a line passing it begins.
struct Opening {
    bool (*begins)(std::string_view line) noexcept;
    Solver solver;
};

// Whether a line begins as an answer header does.
bool begins_answer_header(std::string_view line) noexcept {
    return line.starts_with(clingo_family::answer_prefix);
}

// The first lines that recognise a solver: its banner, or else its family's first protocol line.
constexpr std::array openings{
    Opening{ClingoLines::is_banner, Solver::clingo},
    Opening{ClingconLines::is_banner, Solver::clingcon},
    Opening{ZetesisLines::is_banner, Solver::zetesis},
    Opening{DlvLines::is_banner, Solver::dlv},
    Opening{WaspLines::is_banner, Solver::wasp},
    Opening{begins_answer_header, Solver::clingcon},
    Opening{is_brace_line, Solver::dlv},
};

} // namespace

std::string_view solver_name(Solver solver) noexcept {
    switch (solver) {
    case Solver::clingo:
        return "clingo";
    case Solver::clingcon:
        return "clingcon";
    case Solver::zetesis:
        return "zetesis";
    case Solver::dlv:
        return "dlv";
    case Solver::wasp:
        return "wasp";
    }
    std::unreachable();
}

std::optional<Solver> solver_named(std::string_view name) noexcept {
    const auto found = std::ranges::find(solvers, name, solver_name);
    if (found == solvers.end()) {
        return std::nullopt;
    }
    return *found;
}

std::optional<Solver> recognise(std::string_view line) noexcept {
    const auto found = std::ranges::find_if(
        openings, [line](const Opening &opening) { return opening.begins(line); });
    if (found == openings.end()) {
        return std::nullopt;
    }
    return found->solver;
}

} // namespace mkatoms
