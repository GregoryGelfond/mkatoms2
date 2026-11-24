#ifndef MKATOMS_ASSIGNMENT_READING_HPP
#define MKATOMS_ASSIGNMENT_READING_HPP

#include "mkatoms/assignment.hpp"
#include "mkatoms/refusal.hpp"
#include "separated.hpp"
#include "term_scanner.hpp"

#include <concepts>
#include <cstddef>
#include <expected>
#include <optional>
#include <string_view>

namespace mkatoms {

// The text between the assignments of a line.
inline constexpr std::string_view assignment_separator = " ";

// Returns the assignment that text begins with, if it begins with one.
[[nodiscard]] std::optional<Assignment> leading_assignment(TermScanner &scanner,
                                                           std::string_view text);

// Returns the length of the text an assignment spans.
[[nodiscard]] std::size_t extent(const Assignment &assignment);

// Reads the assignments of a line in order, passing each to keep; refuses a malformed line.
template <std::invocable<const Assignment &> Keep>
[[nodiscard]] std::expected<void, RefusalKind> read_assignments(std::string_view line, Keep keep) {
    TermScanner scanner;
    const auto read_assignment = [&scanner, &keep](std::string_view rest) {
        const std::optional<Assignment> assignment = leading_assignment(scanner, rest);
        if (assignment) {
            keep(*assignment);
        }
        return assignment.transform(extent);
    };
    return read_separated(line, assignment_separator, RefusalKind::malformed_assignment,
                          read_assignment);
}

} // namespace mkatoms

#endif // MKATOMS_ASSIGNMENT_READING_HPP
