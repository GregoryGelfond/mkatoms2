#include "answer_set.hpp"

#include "cost.hpp"
#include "entry.hpp"
#include "refusal.hpp"
#include "term_scanner.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <ranges>
#include <string_view>
#include <utility>

namespace mkatoms {

namespace {

// The text between the assignments of an assignment line.
constexpr std::string_view assignment_separator = " ";

// The text between an assignment's variable and its value.
constexpr std::string_view equals_sign = "=";

// The lengths of an assignment's variable and of its value, which an equals sign joins.
struct AssignmentLengths {
    std::size_t variable;
    std::size_t value;

    // Returns where the value begins, from the start of the assignment.
    [[nodiscard]] constexpr std::size_t value_start() const noexcept {
        return variable + equals_sign.size();
    }
};

// Returns the text that separates the entries of an entry line.
std::string_view spelling(Separator separator) noexcept {
    switch (separator) {
    case Separator::space:
        return " ";
    case Separator::comma_space:
        return ", ";
    }
    std::unreachable();
}

// Returns the kind of entry that a well-formed term is.
EntryKind kind_of(std::string_view term) {
    if (begins_with_symbol(term)) {
        return EntryKind::positive_atom;
    }
    if (term.starts_with('-') && begins_with_symbol(term | std::views::drop(1))) {
        return EntryKind::negated_atom;
    }
    return EntryKind::shown_term;
}

// Returns the lengths of the assignment that text begins with, if the variable that it begins
// with, of a length, is followed by an equals sign and an integer.
std::optional<AssignmentLengths> assignment_with_variable(std::string_view text,
                                                          std::size_t variable_length) {
    const std::string_view after_variable = text | std::views::drop(variable_length);
    if (!after_variable.starts_with(equals_sign)) {
        return std::nullopt;
    }
    return integer_length(after_variable | std::views::drop(equals_sign.size()))
        .transform([variable_length](std::size_t value_length) {
            return AssignmentLengths{.variable = variable_length, .value = value_length};
        });
}

// Returns the lengths of the assignment that text begins with, if it begins with one.
std::optional<AssignmentLengths> leading_assignment(TermScanner &scanner, std::string_view text) {
    return scanner.term_length(text).and_then([text](std::size_t variable_length) {
        return assignment_with_variable(text, variable_length);
    });
}

// Whether the element of a length that text begins with ends its line or is followed by the
// separator.
bool is_delimited(std::string_view text, std::size_t length, std::string_view separator) noexcept {
    const std::string_view after = text | std::views::drop(length);
    return after.empty() || after.starts_with(separator);
}

// Returns the text of a line from an offset on.
std::string_view text_from(std::string_view line, std::size_t offset) noexcept {
    return line | std::views::drop(offset);
}

} // namespace

void AnswerSet::clear() noexcept {
    entry_spans_.clear();
    assignment_spans_.clear();
    cost_.reset();
}

std::expected<void, LineRefusalKind> AnswerSet::assign_entries(std::string_view line,
                                                               Separator separator) {
    entry_line_.assign(line);
    entry_spans_.clear();
    if (entry_line_.empty()) {
        return {};
    }
    const std::string_view between = spelling(separator);
    TermScanner scanner;
    std::size_t offset = 0; // where the next entry begins
    for (;;) {
        const std::string_view rest = text_from(entry_line_, offset);
        const std::optional<std::size_t> length = scanner.term_length(rest);
        if (!length || !is_delimited(rest, *length, between)) {
            entry_spans_.clear();
            return std::unexpected(LineRefusalKind::malformed_entry);
        }
        entry_spans_.push_back(EntrySpan{.text = {.offset = offset, .length = *length},
                                         .kind = kind_of(rest | std::views::take(*length))});
        offset += *length;
        if (offset == entry_line_.size()) {
            return {};
        }
        offset += between.size();
    }
}

std::expected<void, LineRefusalKind> AnswerSet::assign_assignments(std::string_view line) {
    assignment_line_.assign(line);
    assignment_spans_.clear();
    if (assignment_line_.empty()) {
        return {};
    }
    TermScanner scanner;
    std::size_t offset = 0; // where the next assignment begins
    for (;;) {
        const std::string_view rest = text_from(assignment_line_, offset);
        const std::optional<AssignmentLengths> lengths = leading_assignment(scanner, rest);
        if (!lengths ||
            !is_delimited(rest, lengths->value_start() + lengths->value, assignment_separator)) {
            assignment_spans_.clear();
            return std::unexpected(LineRefusalKind::malformed_assignment);
        }
        const Span value{.offset = offset + lengths->value_start(), .length = lengths->value};
        assignment_spans_.push_back(AssignmentSpan{
            .variable = {.offset = offset, .length = lengths->variable}, .value = value});
        offset = value.offset + value.length;
        if (offset == assignment_line_.size()) {
            return {};
        }
        offset += assignment_separator.size();
    }
}

void AnswerSet::assign_cost(Cost cost) { cost_ = std::move(cost); }

const std::optional<Cost> &AnswerSet::cost() const noexcept { return cost_; }

} // namespace mkatoms
