#include "clingcon_lines.hpp"

#include "clasp_lines.hpp"
#include "clingo_family.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"

#include <expected>
#include <optional>
#include <ranges>
#include <string_view>
#include <utility>
#include <variant>

namespace mkatoms {

namespace {

// The header of an answer set's assignment line.
constexpr std::string_view assignment_header = "Assignment:";

// The start of an answer set's cost line.
constexpr std::string_view cost_prefix = "Cost: ";

// Whether an event of clasp's states its conclusion.
bool states_conclusion(const Event &event) noexcept {
    return std::holds_alternative<event::Satisfiable>(event) ||
           std::holds_alternative<event::Unsatisfiable>(event) ||
           std::holds_alternative<event::OptimumProven>(event) ||
           std::holds_alternative<event::Unknown>(event);
}

} // namespace

bool ClingconLines::is_banner(std::string_view line) noexcept {
    return is_clasp_banner(line, banner_name);
}

std::expected<Event, LineRefusalKind> ClingconLines::classify(std::string_view line) {
    switch (block_) {
    case Block::outside:
        return outside_line(line);
    case Block::entry_line:
        return clasp_line(line);
    case Block::after_entries:
        return after_entries_line(line);
    case Block::assignment_line:
        return assignment_line(line);
    case Block::after_assignments:
        return after_assignments_line(line);
    case Block::concluded:
        return clasp_.classify(line);
    }
    std::unreachable();
}

std::optional<Event> ClingconLines::finish() noexcept { return ClaspLines::finish(); }

std::expected<Event, LineRefusalKind> ClingconLines::outside_line(std::string_view line) {
    if (line.starts_with(assignment_header) || line.starts_with(cost_prefix)) {
        return std::unexpected(LineRefusalKind::unrecognised_line);
    }
    return clasp_line(line);
}

std::expected<Event, LineRefusalKind> ClingconLines::clasp_line(std::string_view line) {
    std::expected<Event, LineRefusalKind> classified = clasp_.classify(line);
    if (classified) {
        block_ = block_after(*classified);
    }
    return classified;
}

ClingconLines::Block ClingconLines::block_after(const Event &event) noexcept {
    if (std::holds_alternative<event::AnswerBegins>(event) ||
        std::holds_alternative<event::SettledAnswersFollow>(event)) {
        return Block::entry_line;
    }
    if (std::holds_alternative<event::Entries>(event)) {
        return Block::after_entries;
    }
    if (states_conclusion(event)) {
        return Block::concluded;
    }
    return Block::outside;
}

std::expected<Event, LineRefusalKind> ClingconLines::after_entries_line(std::string_view line) {
    if (line != assignment_header) {
        return clasp_line(line);
    }
    block_ = Block::assignment_line;
    return event::AssignmentsFollow{};
}

Event ClingconLines::assignment_line(std::string_view line) noexcept {
    block_ = Block::after_assignments;
    return event::Assignments{line};
}

std::expected<Event, LineRefusalKind> ClingconLines::after_assignments_line(std::string_view line) {
    if (!line.starts_with(cost_prefix)) {
        return clasp_line(line);
    }
    block_ = Block::outside;
    return clingo_family::reported_cost(line | std::views::drop(cost_prefix.size()));
}

} // namespace mkatoms
