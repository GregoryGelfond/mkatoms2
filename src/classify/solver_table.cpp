#include "solver_table.hpp"

#include "brace_lines.hpp"
#include "clasp_lines.hpp"
#include "mkatoms/solver.hpp"
#include "zetesis_lines.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <string_view>

namespace mkatoms {

namespace {

// Each solver that mkatoms reads.
constexpr std::array rows{
    SolverRow{
        .solver = Solver::clingo,
        .name = "clingo",
        .is_banner = [](std::string_view line) noexcept { return is_clasp_banner(line, "clingo"); },
        .protocol = Protocol::clasp},
    SolverRow{.solver = Solver::clingcon,
              .name = "clingcon",
              .is_banner =
                  [](std::string_view line) noexcept { return is_clasp_banner(line, "clingcon"); },
              .protocol = Protocol::clingcon},
    SolverRow{.solver = Solver::zetesis,
              .name = "zetesis",
              .is_banner = is_zetesis_banner,
              .protocol = Protocol::zetesis},
    SolverRow{
        .solver = Solver::dlv,
        .name = "dlv",
        .is_banner = [](std::string_view line) noexcept { return is_brace_banner(line, "DLV "); },
        .protocol = Protocol::brace},
    SolverRow{
        .solver = Solver::wasp,
        .name = "wasp",
        .is_banner = [](std::string_view line) noexcept { return is_brace_banner(line, "WASP "); },
        .protocol = Protocol::brace},
};

// The name of each solver, in the order of its row.
constexpr std::array names = [] {
    std::array<std::string_view, rows.size()> each{};
    std::ranges::transform(rows, each.begin(), &SolverRow::name);
    return each;
}();

} // namespace

std::span<const SolverRow> solver_table() noexcept { return rows; }

std::span<const std::string_view> solver_names() noexcept { return names; }

const SolverRow &row_of(Solver solver) noexcept {
    return *std::ranges::find(rows, solver, &SolverRow::solver);
}

std::optional<Solver> solver_of_banner(std::string_view line) noexcept {
    const auto *const found =
        std::ranges::find_if(rows, [line](const SolverRow &row) { return row.is_banner(line); });
    if (found == rows.end()) {
        return std::nullopt;
    }
    return found->solver;
}

} // namespace mkatoms
