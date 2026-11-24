#include "mkatoms/assignment.hpp"

#include "mkatoms/refusal.hpp"
#include "separated.hpp"
#include "term_scanner.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <string_view>
#include <vector>

namespace mkatoms {

namespace {

// The text between the assignments of a line.
constexpr std::string_view assignment_separator = " ";

// The text between an assignment's variable and its value.
constexpr std::string_view equals_sign = "=";

// Returns the assignment that text begins with, if it begins with one.
std::optional<Assignment> leading_assignment(TermScanner &scanner, std::string_view text) {
    const std::optional<std::size_t> variable_length = scanner.term_length(text);
    if (!variable_length) {
        return std::nullopt;
    }
    const std::string_view after_variable = text.substr(*variable_length);
    if (!after_variable.starts_with(equals_sign)) {
        return std::nullopt;
    }
    const std::string_view after_equals = after_variable.substr(equals_sign.size());
    return integer_length(after_equals).transform([&](std::size_t value_length) {
        return Assignment{text.substr(0, *variable_length), after_equals.substr(0, value_length)};
    });
}

// Returns the length of the text an assignment spans.
std::size_t extent(const Assignment &assignment) {
    return assignment.variable.size() + equals_sign.size() + assignment.value.size();
}

} // namespace

std::expected<void, RefusalKind> split_assignments(std::string_view line,
                                                   std::vector<Assignment> &assignments) {
    assignments.clear();
    TermScanner scanner;
    const auto read_assignment = [&scanner, &assignments](std::string_view rest) {
        const std::optional<Assignment> assignment = leading_assignment(scanner, rest);
        if (assignment) {
            assignments.push_back(*assignment);
        }
        return assignment.transform(extent);
    };
    return read_separated(line, assignment_separator, RefusalKind::malformed_assignment,
                          read_assignment)
        .or_else([&assignments](RefusalKind refusal) -> std::expected<void, RefusalKind> {
            assignments.clear();
            return std::unexpected(refusal);
        });
}

} // namespace mkatoms
