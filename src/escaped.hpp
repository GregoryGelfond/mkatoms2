#ifndef MKATOMS_ESCAPED_HPP
#define MKATOMS_ESCAPED_HPP

#include <string>
#include <string_view>

namespace mkatoms {

// Returns text as a diagnostic quotes it: printable ASCII and each well-formed UTF-8 character at
// or above U+00A0 but a bidirectional formatting character as they are, and every other byte as a
// backslash, an x and two lower-case hexadecimal digits.
[[nodiscard]] std::string escaped(std::string_view text);

} // namespace mkatoms

#endif // MKATOMS_ESCAPED_HPP
