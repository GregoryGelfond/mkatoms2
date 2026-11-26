#ifndef MKATOMS_SOLVER_HPP
#define MKATOMS_SOLVER_HPP

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace mkatoms {

// The solvers whose output mkatoms reads.
enum class Solver : std::uint8_t { clingo, clingcon, zetesis, dlv, wasp };

// Returns the name that names a solver on the command line, such as "clingo".
[[nodiscard]] std::string_view solver_name(Solver solver) noexcept;

// Returns the names that name the solvers on the command line, one for each solver that mkatoms
// reads, in a fixed order.
[[nodiscard]] std::span<const std::string_view> solver_names() noexcept;

// Returns the solver that a name names, if it names one.
[[nodiscard]] std::optional<Solver> solver_named(std::string_view name) noexcept;

// Returns the solver whose transcript a first non-blank line begins, if it begins one.
[[nodiscard]] std::optional<Solver> recognise(std::string_view line) noexcept;

} // namespace mkatoms

#endif // MKATOMS_SOLVER_HPP
