#ifndef MKATOMS_ESCAPED_HPP
#define MKATOMS_ESCAPED_HPP

#include <string>
#include <string_view>

// Returns text as a diagnostic quotes it: printable ASCII and each well-formed UTF-8 character at
// or above U+00A0 as they are, and every other byte as \xHH, in lower-case hexadecimal.
[[nodiscard]] std::string escaped(std::string_view text);

#endif // MKATOMS_ESCAPED_HPP
