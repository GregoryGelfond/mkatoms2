#ifndef MKATOMS_ASSIGNMENT_HPP
#define MKATOMS_ASSIGNMENT_HPP

#include <string_view>

namespace mkatoms {

// A clingcon variable, a ground term, paired with its integer value.
struct Assignment {
    std::string_view variable;
    std::string_view value;

    friend bool operator==(const Assignment &, const Assignment &) = default;
};

} // namespace mkatoms

#endif // MKATOMS_ASSIGNMENT_HPP
