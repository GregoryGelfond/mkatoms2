#ifndef MKATOMS_ASSIGNMENT_HPP
#define MKATOMS_ASSIGNMENT_HPP

#include "mkatoms/refusal.hpp"

#include <expected>
#include <string_view>
#include <vector>

namespace mkatoms {

// A clingcon variable, a ground term, paired with its integer value.
struct Assignment {
    std::string_view variable;
    std::string_view value;

    friend bool operator==(const Assignment &, const Assignment &) = default;
};

// Replaces assignments with those of an assignment line, each referring to it; a refusal
// leaves none.
[[nodiscard]] std::expected<void, LineRefusalKind>
split_assignments(std::string_view line, std::vector<Assignment> &assignments);

} // namespace mkatoms

#endif // MKATOMS_ASSIGNMENT_HPP
