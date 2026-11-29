#include "escaped.hpp"

#include <format>
#include <ranges>
#include <string>
#include <string_view>

namespace mkatoms {

namespace {

// Whether a byte is printable ASCII, from the space to the tilde.
constexpr bool is_printable_ascii(char byte) noexcept { return byte >= ' ' && byte <= '~'; }

// Returns a byte as a diagnostic quotes it: itself if it is printable ASCII, and otherwise a
// backslash, an x and two lower-case hexadecimal digits.
std::string escaped_byte(char byte) {
    if (is_printable_ascii(byte)) {
        return std::string(1, byte);
    }
    return std::format("\\x{:02x}", static_cast<unsigned char>(byte));
}

} // namespace

std::string escaped(std::string_view text) {
    return text | std::views::transform(escaped_byte) | std::views::join |
           std::ranges::to<std::string>();
}

} // namespace mkatoms
