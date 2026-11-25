#include "escaped.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <iterator>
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

// Returns a byte of a text.
unsigned char byte_at(std::string_view text, std::size_t position) noexcept {
    return static_cast<unsigned char>(text[position]);
}

// Whether a byte continues a UTF-8 character.
bool continues_character(char byte) noexcept {
    return continuation.holds(static_cast<unsigned char>(byte));
}

// Returns the length of the character at the front of text that a diagnostic writes as it is, if
// one is there.
std::optional<std::size_t> passing_length(std::string_view text) noexcept {
    const unsigned char lead = byte_at(text, 0);
    if (printable_ascii.holds(lead)) {
        return 1;
    }
    const auto shape =
        std::ranges::find_if(shapes, [lead](const Shape &each) { return each.lead.holds(lead); });
    if (shape == shapes.end() || text.size() < shape->length ||
        !shape->second.holds(byte_at(text, 1)) ||
        !std::ranges::all_of(text.substr(2, shape->length - 2), continues_character)) {
        return std::nullopt;
    }
    return shape->length;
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
