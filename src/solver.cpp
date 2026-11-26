#include "mkatoms/solver.hpp"

#include "classify/brace_lines.hpp"
#include "classify/clasp_lines.hpp"
#include "classify/solver_table.hpp"

#include <algorithm>
#include <optional>
#include <span>
#include <string_view>

namespace mkatoms {

namespace {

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

std::string_view solver_name(Solver solver) noexcept { return row_of(solver).name; }

std::optional<Solver> solver_named(std::string_view name) noexcept {
    const std::span<const SolverRow> table = solver_table();
    const auto found = std::ranges::find(table, name, &SolverRow::name);
    if (found == table.end()) {
        return std::nullopt;
    }
    return found->solver;
}

std::optional<Solver> recognise(std::string_view line) noexcept {
    return solver_of_banner(line).or_else([line] { return solver_without_preamble(line); });
}

} // namespace mkatoms
