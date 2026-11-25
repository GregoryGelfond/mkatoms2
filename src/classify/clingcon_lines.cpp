#include "clingcon_lines.hpp"

#include "mkatoms/cost.hpp"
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
    return Cost::positional(line.substr(cost_prefix.size())).transform([](Cost cost) -> Event {
        return event::CostReported{std::move(cost)};
    });
}

} // namespace mkatoms
