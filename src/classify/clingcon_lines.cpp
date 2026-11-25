#include "clingcon_lines.hpp"

#include "clasp_lines.hpp"
#include "clingo_family.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"

#include <expected>
#include <optional>
#include <string_view>
#include <utility>
#include <variant>

namespace mkatoms {

namespace {

// The header of an answer set's assignment line.
constexpr std::string_view assignment_header = "Assignment:";

// The start of an answer set's cost line.
constexpr std::string_view cost_prefix = "Cost: ";

} // namespace

bool ClingconLines::is_banner(std::string_view line) noexcept {
    return is_clasp_banner(line, banner_name);
}

std::expected<Event, RefusalKind> ClingconLines::classify(std::string_view line) {
    switch (block_) {
    case Block::outside:
        return clasp_line(line);
    case Block::after_entries:
        return after_entries_line(line);
    case Block::assignment_line:
        return assignment_line(line);
    case Block::after_assignments:
        return after_assignments_line(line);
    }
    std::unreachable();
}

std::optional<Event> ClingconLines::finish() const noexcept { return clasp_.finish(); }

std::expected<Event, RefusalKind> ClingconLines::clasp_line(std::string_view line) {
    std::expected<Event, RefusalKind> classified = clasp_.classify(line);
    const bool entry_line = classified && std::holds_alternative<event::Entries>(*classified);
    block_ = entry_line ? Block::after_entries : Block::outside;
    return classified;
}

std::expected<Event, RefusalKind> ClingconLines::after_entries_line(std::string_view line) {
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

std::expected<Event, RefusalKind> ClingconLines::after_assignments_line(std::string_view line) {
    if (!line.starts_with(cost_prefix)) {
        return clasp_line(line);
    }
    block_ = Block::outside;
    return clingo_family::reported_cost(line.substr(cost_prefix.size()));
}

} // namespace mkatoms
