#ifndef MKATOMS_ASSIGNMENT_READING_HPP
#define MKATOMS_ASSIGNMENT_READING_HPP

#include "mkatoms/assignment.hpp"
#include "mkatoms/refusal.hpp"
#include "separated.hpp"
#include "term_scanner.hpp"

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
[[nodiscard]] std::size_t extent(const Assignment &assignment) noexcept;

// Reads the assignments of a line in order, passing each to keep; refuses a malformed line.
template <ElementKeeper<Assignment> Keep>
[[nodiscard]] std::expected<void, LineRefusalKind> read_assignments(std::string_view line,
                                                                    Keep keep) {
    TermScanner scanner;
    const auto read_assignment = [&scanner](std::string_view rest) {
        return leading_assignment(scanner, rest);
    };
    return read_separated<Assignment>(line, assignment_separator,
                                      LineRefusalKind::malformed_assignment, read_assignment, keep);
}

} // namespace mkatoms

#endif // MKATOMS_ASSIGNMENT_READING_HPP
