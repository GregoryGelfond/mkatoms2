#include "escaped.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <format>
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

TEST_CASE("each byte from 0x80 up is written as an escape") {
    const int byte = GENERATE(range(0x80, 0x100));
    CAPTURE(byte);
    CHECK(escaped(std::string(1, static_cast<char>(byte))) == std::format(R"(\x{:02x})", byte));
}

TEST_CASE("a character beyond ASCII is written as the escapes of its bytes") {
    CHECK(escaped("caf\xC3\xA9") == R"(caf\xc3\xa9)");
}

TEST_CASE("a right-to-left override is written as the escapes of its bytes") {
    // NOLINTBEGIN(misc-misleading-bidirectional): the override is spelled in escapes
    CHECK(escaped("a\xE2\x80\xAE"
                  "b") == R"(a\xe2\x80\xaeb)");
    // NOLINTEND(misc-misleading-bidirectional)
}
