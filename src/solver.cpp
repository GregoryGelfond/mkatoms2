#include "mkatoms/solver.hpp"

#include "classify/brace_lines.hpp"
#include "classify/clasp_lines.hpp"
#include "classify/classifier.hpp"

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

// Returns the solver read from a protocol line that begins a transcript without a preamble.
std::optional<Solver> solver_without_preamble(std::string_view line) noexcept {
    if (is_timed_answer_header(line)) {
        return Solver::clingcon;
    }
    if (is_brace_line(line)) {
        return Solver::dlv;
    }
    return std::nullopt;
}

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
    const auto *const found = std::ranges::find(solvers, name, solver_name);
    if (found == solvers.end()) {
        return std::nullopt;
    }
    return *found;
}

std::optional<Solver> recognise(std::string_view line) noexcept {
    return solver_of_banner(line).or_else([line] { return solver_without_preamble(line); });
}

} // namespace mkatoms
