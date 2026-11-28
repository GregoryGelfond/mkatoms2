#include "mkatoms/escaped.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <ranges>
#include <string>
#include <string_view>

namespace {

using mkatoms::escaped;

// Returns the bytes of printable ASCII, from the space to the tilde.
std::string printable_ascii() {
    return std::views::iota(' ', static_cast<char>('~' + 1)) | std::ranges::to<std::string>();
}

} // namespace

TEST_CASE("printable ASCII passes unchanged") {
    CHECK(escaped(printable_ascii()) == printable_ascii());
}

TEST_CASE("a backslash passes unchanged") { CHECK(escaped(R"(a\x1b)") == R"(a\x1b)"); }

TEST_CASE("a control byte is written as an escape") {
    const auto [control, escape] = GENERATE(table<std::string_view, std::string_view>({
        {std::string_view{"\0", 1}, R"(\x00)"},
        {"\n", R"(\x0a)"},
        {"\x1b", R"(\x1b)"},
        {"\x1f", R"(\x1f)"},
        {"\x7f", R"(\x7f)"},
    }));
    CHECK(escaped(control) == escape);
}

TEST_CASE("an escape writes its byte in lower-case hexadecimal") {
    CHECK(escaped("\xAB") == R"(\xab)");
}

TEST_CASE("a well-formed character at or above U+00A0 passes unchanged") {
    const std::string_view character = GENERATE("\xC2\xA0",          // U+00A0
                                                "\xC3\xA9",          // é
                                                "\xDF\xBF",          // U+07FF
                                                "\xE0\xA0\x80",      // U+0800
                                                "\xE2\x82\xAC",      // €
                                                "\xED\x9F\xBF",      // U+D7FF
                                                "\xEE\x80\x80",      // U+E000
                                                "\xEF\xBF\xBF",      // U+FFFF
                                                "\xF0\x90\x80\x80",  // U+10000
                                                "\xF1\x80\x80\x80",  // U+40000
                                                "\xF3\xBF\xBF\xBF",  // U+FFFFF
                                                "\xF4\x8F\xBF\xBF"); // U+10FFFF
    CHECK(escaped(character) == character);
}

TEST_CASE("a well-formed character followed by printable ASCII passes unchanged") {
    const std::string_view text = GENERATE("\xC3\xA9z",          // é, then z
                                           "\xE2\x82\xAC!",      // €, then !
                                           "\xF0\x90\x80\x80~"); // U+10000, then ~
    CHECK(escaped(text) == text);
}

TEST_CASE("a bidirectional formatting character is written as an escape per byte") {
    // NOLINTBEGIN(misc-misleading-bidirectional): each character is spelled in escapes
    const auto [character, escapes] = GENERATE(table<std::string_view, std::string_view>({
        {"\xD8\x9C", R"(\xd8\x9c)"},         // U+061C
        {"\xE2\x80\x8E", R"(\xe2\x80\x8e)"}, // U+200E
        {"\xE2\x80\x8F", R"(\xe2\x80\x8f)"}, // U+200F
        {"\xE2\x80\xAA", R"(\xe2\x80\xaa)"}, // U+202A
        {"\xE2\x80\xAB", R"(\xe2\x80\xab)"}, // U+202B
        {"\xE2\x80\xAC", R"(\xe2\x80\xac)"}, // U+202C
        {"\xE2\x80\xAD", R"(\xe2\x80\xad)"}, // U+202D
        {"\xE2\x80\xAE", R"(\xe2\x80\xae)"}, // U+202E
        {"\xE2\x81\xA6", R"(\xe2\x81\xa6)"}, // U+2066
        {"\xE2\x81\xA7", R"(\xe2\x81\xa7)"}, // U+2067
        {"\xE2\x81\xA8", R"(\xe2\x81\xa8)"}, // U+2068
        {"\xE2\x81\xA9", R"(\xe2\x81\xa9)"}, // U+2069
    }));
    // NOLINTEND(misc-misleading-bidirectional)
    CHECK(escaped(character) == escapes);
}

TEST_CASE("a character beside the bidirectional formatting characters passes unchanged") {
    const std::string_view character = GENERATE("\xD8\x9B",     // U+061B
                                                "\xD8\x9D",     // U+061D
                                                "\xE2\x80\x8D", // U+200D
                                                "\xE2\x80\x90", // U+2010
                                                "\xE2\x80\xA9", // U+2029
                                                "\xE2\x80\xAF", // U+202F
                                                "\xE2\x81\xA5", // U+2065
                                                "\xE2\x81\xAA"  // U+206A
    );
    CHECK(escaped(character) == character);
}

TEST_CASE("a C1 control is written as two escapes") {
    const auto [control, escapes] = GENERATE(table<std::string_view, std::string_view>({
        {"\xC2\x80", R"(\xc2\x80)"}, // U+0080
        {"\xC2\x85", R"(\xc2\x85)"}, // U+0085
        {"\xC2\x9F", R"(\xc2\x9f)"}, // U+009F
    }));
    CHECK(escaped(control) == escapes);
}

TEST_CASE("a lone 0xC3 at the end is written as an escape") {
    CHECK(escaped("a\xC3") == R"(a\xc3)");
}

TEST_CASE("a cut-short character is written as escapes, though bytes after the text complete it") {
    constexpr std::string_view no_break_space = "\xC2\xA0"; // U+00A0
    CHECK(escaped(no_break_space.substr(0, 1)) == R"(\xc2)");
}

TEST_CASE("malformed UTF-8 is written as one escape per byte") {
    const auto [malformed, escapes] = GENERATE(table<std::string_view, std::string_view>({
        {"\xC0\x80", R"(\xc0\x80)"},                         // an overlong U+0000
        {"\xE0\x80\x80", R"(\xe0\x80\x80)"},                 // an overlong U+0000
        {"\xED\xA0\x80", R"(\xed\xa0\x80)"},                 // the surrogate U+D800
        {"\xF4\x90\x80\x80", R"(\xf4\x90\x80\x80)"},         // beyond U+10FFFF
        {"\xF8\x88\x80\x80\x80", R"(\xf8\x88\x80\x80\x80)"}, // a lead byte of no character
        {"\x80", R"(\x80)"},                                 // a continuation without a lead
        {"\xE2\x82(", R"(\xe2\x82()"},                       // a character cut short
        {"\xE2\x82", R"(\xe2\x82)"},                         // a character the text ends inside
        {"\xC3\xC3\xA9", "\\xc3\xC3\xA9"},                   // a lone lead, then é
    }));
    CHECK(escaped(malformed) == escapes);
}
