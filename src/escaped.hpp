#ifndef MKATOMS_ESCAPED_HPP
#define MKATOMS_ESCAPED_HPP

#include <string>
#include <string_view>

namespace mkatoms {

// Returns text as a diagnostic quotes it: printable ASCII as it is, and every other byte as a
// backslash, an x and two lower-case hexadecimal digits.
[[nodiscard]] std::string escaped(std::string_view text);

} // namespace mkatoms

#endif // MKATOMS_ESCAPED_HPP
