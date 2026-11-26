#include "term_scanner.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cstddef>
#include <optional>
#include <string_view>

TEST_CASE("a term scanner reads a term after failing to read one") {
    mkatoms::TermScanner scanner;
    REQUIRE_FALSE(scanner.term_length("f(a").has_value());
    CHECK(scanner.term_length("b") == std::optional<std::size_t>{1});
}

TEST_CASE("a character that follows z in ASCII does not begin a symbol") {
    const std::string_view text = GENERATE("{a}", "|a|", "}a", "~a");
    CAPTURE(text);
    CHECK_FALSE(mkatoms::begins_with_symbol(text));
}

TEST_CASE("only a comma separates the terms of a group") {
    const std::string_view text = GENERATE("f(a;b)", "(a;b)");
    CAPTURE(text);
    mkatoms::TermScanner scanner;
    CHECK_FALSE(scanner.term_length(text).has_value());
}
