#include "mkatoms/answer_set.hpp"

#include "assignment_reading.hpp"
#include "entry_reading.hpp"
#include "mkatoms/assignment.hpp"
#include "mkatoms/cost.hpp"
#include "mkatoms/entry.hpp"
#include "mkatoms/refusal.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace mkatoms {

void AnswerSet::clear() noexcept {
    entry_line_.clear();
    entry_spans_.clear();
    assignment_line_.clear();
    assignment_spans_.clear();
    cost_.reset();
}

std::expected<void, LineRefusalKind> AnswerSet::assign_entries(std::string_view line,
                                                               Separator separator) {
    entry_line_.assign(line);
    entry_spans_.clear();
    const auto keep = [this](const Entry &entry) {
        entry_spans_.push_back(
            EntrySpan{.text = span_in(entry_line_, entry.text), .kind = entry.kind});
    };
    return read_entries(entry_line_, separator, keep)
        .or_else([this](LineRefusalKind refusal) -> std::expected<void, LineRefusalKind> {
            entry_line_.clear();
            entry_spans_.clear();
            return std::unexpected(refusal);
        });
}

std::expected<void, LineRefusalKind> AnswerSet::assign_assignments(std::string_view line) {
    assignment_line_.assign(line);
    assignment_spans_.clear();
    const auto keep = [this](const Assignment &assignment) {
        assignment_spans_.push_back(
            AssignmentSpan{.variable = span_in(assignment_line_, assignment.variable),
                           .value = span_in(assignment_line_, assignment.value)});
    };
    return read_assignments(assignment_line_, keep)
        .or_else([this](LineRefusalKind refusal) -> std::expected<void, LineRefusalKind> {
            assignment_line_.clear();
            assignment_spans_.clear();
            return std::unexpected(refusal);
        });
}

void AnswerSet::assign_cost(Cost cost) { cost_ = std::move(cost); }

const std::optional<Cost> &AnswerSet::cost() const noexcept { return cost_; }

AnswerSet::Span AnswerSet::span_in(const std::string &line, std::string_view part) noexcept {
    return Span{.offset = static_cast<std::size_t>(part.data() - line.data()),
                .length = part.size()};
}

} // namespace mkatoms
