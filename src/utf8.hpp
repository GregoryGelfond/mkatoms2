#ifndef MKATOMS_UTF8_HPP
#define MKATOMS_UTF8_HPP

#include <cstddef>
#include <limits>

namespace mkatoms {

// The top bits of a byte that mark what it is in UTF-8, and how many they are.
struct ByteMarker {
    unsigned int bits;
    std::size_t width;
};

// The marker of a byte that continues a UTF-8 character: its top two bits, 10.
inline constexpr ByteMarker continuation_marker{.bits = 0b10U, .width = 2};

// How many bits of a code point a continuation byte holds: those below its marker.
inline constexpr std::size_t continuation_payload_bits =
    std::size_t{std::numeric_limits<unsigned char>::digits} - continuation_marker.width;

// Whether a byte continues a UTF-8 character, rather than beginning one.
[[nodiscard]] constexpr bool continues_character(char byte) noexcept {
    return (static_cast<unsigned int>(static_cast<unsigned char>(byte)) >>
            continuation_payload_bits) == continuation_marker.bits;
}

} // namespace mkatoms

#endif // MKATOMS_UTF8_HPP
