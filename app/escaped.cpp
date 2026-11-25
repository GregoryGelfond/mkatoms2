#include "escaped.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <iterator>
#include <limits>
#include <optional>
#include <string>
#include <string_view>

namespace {

// The bytes from first to last.
struct ByteRange {
    unsigned char first;
    unsigned char last;

    // Whether the range holds a byte.
    [[nodiscard]] constexpr bool holds(unsigned char byte) const noexcept {
        return first <= byte && byte <= last;
    }
};

// The bytes of printable ASCII, from the space to the tilde.
constexpr ByteRange printable_ascii{.first = 0x20, .last = 0x7E};

// The bytes that continue a UTF-8 character.
constexpr ByteRange continuation{.first = 0x80, .last = 0xBF};

// The bytes of a well-formed UTF-8 character of more than one byte: the range of its lead byte,
// its length, and the range of its second byte; continuation bytes fill the rest of its length.
struct Shape {
    ByteRange lead;
    std::size_t length;
    ByteRange second;
};

// The well-formed UTF-8 characters at or above U+00A0, as the Unicode Standard's Table 3-7 shapes
// them.
constexpr std::array shapes{
    Shape{.lead = {0xC2, 0xC2}, .length = 2, .second = {0xA0, 0xBF}}, // U+00A0 to U+00BF
    Shape{.lead = {0xC3, 0xDF}, .length = 2, .second = {0x80, 0xBF}}, // U+00C0 to U+07FF
    Shape{.lead = {0xE0, 0xE0}, .length = 3, .second = {0xA0, 0xBF}}, // U+0800 to U+0FFF
    Shape{.lead = {0xE1, 0xEC}, .length = 3, .second = {0x80, 0xBF}}, // U+1000 to U+CFFF
    Shape{.lead = {0xED, 0xED}, .length = 3, .second = {0x80, 0x9F}}, // U+D000 to U+D7FF
    Shape{.lead = {0xEE, 0xEF}, .length = 3, .second = {0x80, 0xBF}}, // U+E000 to U+FFFF
    Shape{.lead = {0xF0, 0xF0}, .length = 4, .second = {0x90, 0xBF}}, // U+10000 to U+3FFFF
    Shape{.lead = {0xF1, 0xF3}, .length = 4, .second = {0x80, 0xBF}}, // U+40000 to U+FFFFF
    Shape{.lead = {0xF4, 0xF4}, .length = 4, .second = {0x80, 0x8F}}, // U+100000 to U+10FFFF
};

// The code points from first to last.
struct CodePointRange {
    char32_t first;
    char32_t last;

    // Whether the range holds a code point.
    [[nodiscard]] constexpr bool holds(char32_t code_point) const noexcept {
        return first <= code_point && code_point <= last;
    }
};

// The bidirectional formatting characters, which reorder how the text around them displays.
constexpr std::array bidirectional_formatting{
    CodePointRange{.first = U'\u061C', .last = U'\u061C'},
    CodePointRange{.first = U'\u200E', .last = U'\u200F'},
    CodePointRange{.first = U'\u202A', .last = U'\u202E'},
    CodePointRange{.first = U'\u2066', .last = U'\u2069'},
};

// How many top bits of a continuation byte mark it as one: 10.
constexpr std::size_t continuation_marker_bits = 2;

// How many bits of a code point each continuation byte holds: those below its marker.
constexpr std::size_t continuation_payload_bits =
    std::size_t{std::numeric_limits<unsigned char>::digits} - continuation_marker_bits;

// Returns how many top bits of the lead byte of a character of a length mark it: as many ones as
// the length, then a zero.
constexpr std::size_t lead_marker_bits(std::size_t length) noexcept { return length + 1; }

// Returns a byte of a text.
unsigned char byte_at(std::string_view text, std::size_t position) noexcept {
    return static_cast<unsigned char>(text[position]);
}

// Whether a byte continues a UTF-8 character.
bool continues_character(char byte) noexcept {
    return continuation.holds(static_cast<unsigned char>(byte));
}

// Returns the length of the well-formed UTF-8 character of more than one byte, at or above U+00A0,
// at the front of text, if one is there.
std::optional<std::size_t> character_length(std::string_view text) noexcept {
    const unsigned char lead = byte_at(text, 0);
    const auto shape =
        std::ranges::find_if(shapes, [lead](const Shape &each) { return each.lead.holds(lead); });
    if (shape == shapes.end() || text.size() < shape->length ||
        !shape->second.holds(byte_at(text, 1)) ||
        !std::ranges::all_of(text.substr(2, shape->length - 2), continues_character)) {
        return std::nullopt;
    }
    return shape->length;
}

// Returns the bits of a byte below its marker, which is as many of its top bits as marker_bits.
char32_t bits_below_marker(char byte, std::size_t marker_bits) noexcept {
    return static_cast<unsigned char>(byte) &
           (char32_t{std::numeric_limits<unsigned char>::max()} >> marker_bits);
}

// Returns the code point of a well-formed UTF-8 character of more than one byte.
char32_t code_point_of(std::string_view character) noexcept {
    return std::ranges::fold_left(
        character.substr(1),
        bits_below_marker(character.front(), lead_marker_bits(character.size())),
        [](char32_t code_point, char byte) {
            return (code_point << continuation_payload_bits) |
                   bits_below_marker(byte, continuation_marker_bits);
        });
}

// Whether a character is a bidirectional formatting character.
bool formats_direction(std::string_view character) noexcept {
    const char32_t code_point = code_point_of(character);
    return std::ranges::any_of(bidirectional_formatting, [code_point](const CodePointRange &range) {
        return range.holds(code_point);
    });
}

// Returns the length of the character at the front of text that a diagnostic writes as it is, if
// one is there.
std::optional<std::size_t> passing_length(std::string_view text) noexcept {
    if (printable_ascii.holds(byte_at(text, 0))) {
        return 1;
    }
    return character_length(text).and_then(
        [text](std::size_t length) -> std::optional<std::size_t> {
            if (formats_direction(text.substr(0, length))) {
                return std::nullopt;
            }
            return length;
        });
}

// Appends a byte written as a backslash, an x and two lower-case hexadecimal digits.
void append_escape(std::string &written, unsigned char byte) {
    std::format_to(std::back_inserter(written), "\\x{:02x}", byte);
}

} // namespace

std::string escaped(std::string_view text) {
    std::string written;
    written.reserve(text.size());
    std::string_view unwritten = text;
    while (!unwritten.empty()) {
        if (const std::optional<std::size_t> length = passing_length(unwritten)) {
            written.append(unwritten.substr(0, *length));
            unwritten.remove_prefix(*length);
        } else {
            append_escape(written, byte_at(unwritten, 0));
            unwritten.remove_prefix(1);
        }
    }
    return written;
}
