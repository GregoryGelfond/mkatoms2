#include "mkatoms/assignment.hpp"

#include "assignment_reading.hpp"
#include "mkatoms/refusal.hpp"
#include "term_scanner.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <ranges>
#include <string_view>
#include <vector>

namespace mkatoms {

namespace {

// The text between an assignment's variable and its value.
constexpr std::string_view equals_sign = "=";

} // namespace

std::optional<Assignment> leading_assignment(TermScanner &scanner, std::string_view text) {
    const std::optional<std::size_t> variable_length = scanner.term_length(text);
    if (!variable_length) {
        return std::nullopt;
    }
    const std::string_view after_variable = text | std::views::drop(*variable_length);
    if (!after_variable.starts_with(equals_sign)) {
        return std::nullopt;
    }
    const std::string_view after_equals = after_variable | std::views::drop(equals_sign.size());
    return integer_length(after_equals).transform([&](std::size_t value_length) {
        return Assignment{.variable = text | std::views::take(*variable_length),
                          .value = after_equals | std::views::take(value_length)};
    });
}

std::size_t extent(const Assignment &assignment) noexcept {
    return assignment.variable.size() + equals_sign.size() + assignment.value.size();
}

std::expected<void, LineRefusalKind> split_assignments(std::string_view line,
                                                       std::vector<Assignment> &assignments) {
    assignments.clear();
    const auto keep = [&assignments](const Assignment &assignment) {
        assignments.push_back(assignment);
    };
    return read_assignments(line, keep)
        .or_else([&assignments](LineRefusalKind refusal) -> std::expected<void, LineRefusalKind> {
            assignments.clear();
            return std::unexpected(refusal);
        });
}

} // namespace mkatoms
