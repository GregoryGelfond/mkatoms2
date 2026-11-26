#ifndef MKATOMS_SOLVER_TABLE_HPP
#define MKATOMS_SOLVER_TABLE_HPP

#include "mkatoms/solver.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace mkatoms {

// The protocols that the solvers print, each read by a classifier of its own: clasp's, clingcon's,
// zetesis's, and the brace lines.
enum class Protocol : std::uint8_t { clasp, clingcon, zetesis, brace };

// A solver that mkatoms reads: its name on the command line, the test of whether a line is its
// banner, and the protocol it prints.
struct SolverRow {
    Solver solver;
    std::string_view name;
    bool (*is_banner)(std::string_view line) noexcept;
    Protocol protocol;
};

// Returns a row for each solver that mkatoms reads.
[[nodiscard]] std::span<const SolverRow> solver_table() noexcept;

// Returns the row at a solver's enumerator's index, terminating if the table has none there.
[[nodiscard]] const SolverRow &row_of(Solver solver) noexcept;

// Returns the solver whose banner a line is, if it is any solver's banner.
[[nodiscard]] std::optional<Solver> solver_of_banner(std::string_view line) noexcept;

} // namespace mkatoms

#endif // MKATOMS_SOLVER_TABLE_HPP
