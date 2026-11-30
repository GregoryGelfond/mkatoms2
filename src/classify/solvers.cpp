#include "solvers.hpp"

#include "brace_lines.hpp"
#include "clasp_lines.hpp"
#include "classification.hpp"
#include "digits.hpp"
#include "event.hpp"
#include "refusal.hpp"
#include "zetesis_lines.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>
#include <utility>
#include <variant>

namespace mkatoms {

namespace {

// Each solver that mkatoms reads.
constexpr std::array rows{
    SolverRow{.solver = Solver::clingo,
              .name = "clingo",
              .banner_prefix = "clingo version ",
              .protocol = ClaspLines{}},
    SolverRow{.solver = Solver::clingcon,
              .name = "clingcon",
              .banner_prefix = "clingcon version ",
              .protocol = ClaspLines{}},
    SolverRow{.solver = Solver::zetesis,
              .name = "zetesis",
              .banner_prefix = "zetesis ",
              .protocol = ZetesisLines{}},
    SolverRow{
        .solver = Solver::dlv, .name = "dlv", .banner_prefix = "DLV ", .protocol = BraceLines{}},
    SolverRow{
        .solver = Solver::wasp, .name = "wasp", .banner_prefix = "WASP ", .protocol = BraceLines{}},
};

// Each row holds the solver whose enumerator is the row's index.
static_assert(
    std::ranges::all_of(std::views::iota(std::size_t{0}, rows.size()), [](std::size_t index) {
        return std::size_t{std::to_underlying(rows.at(index).solver)} == index;
    }));

// Whether a text begins with a version: digits, a dot and digits, as in 5.8.2.
bool begins_with_version(std::string_view text) noexcept {
    const std::size_t major_length = leading_digit_count(text);
    return major_length != 0 && (text | std::views::drop(major_length)).starts_with('.') &&
           leading_digit_count(text | std::views::drop(major_length + 1)) != 0;
}

// Whether a line is a solver's banner: its banner prefix, then a version.
bool is_banner(std::string_view line, const SolverRow &row) noexcept {
    return line.starts_with(row.banner_prefix) &&
           begins_with_version(line | std::views::drop(row.banner_prefix.size()));
}

// Returns the solver of the row that a search of the table found, if it found one.
std::optional<Solver> solver_found(const SolverRow *found) noexcept {
    if (found == rows.end()) {
        return std::nullopt;
    }
    return found->solver;
}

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

std::span<const SolverRow> solver_table() noexcept { return rows; }

// NOLINTNEXTLINE(bugprone-exception-escape): at() throws only past the table, which terminates
const SolverRow &row_of(Solver solver) noexcept { return rows.at(std::to_underlying(solver)); }

std::optional<Solver> solver_named(std::string_view name) noexcept {
    return solver_found(std::ranges::find(rows, name, &SolverRow::name));
}

std::optional<Solver> solver_of_banner(std::string_view line) noexcept {
    return solver_found(
        std::ranges::find_if(rows, [line](const SolverRow &row) { return is_banner(line, row); }));
}

std::optional<Solver> recognise(std::string_view line) noexcept {
    return solver_of_banner(line).or_else([line] { return solver_without_preamble(line); });
}

Classifier::Classifier(Solver solver) : lines_{row_of(solver).protocol} {}

Classification Classifier::classify(std::string_view line) {
    if (first_non_blank_line_ == FirstNonBlankLine::read && solver_of_banner(line)) {
        return std::unexpected(LineRefusalKind::unrecognised_line);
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

} // namespace mkatoms
