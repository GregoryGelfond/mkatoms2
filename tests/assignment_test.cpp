#include "mkatoms/assignment.hpp"

#include "mkatoms/refusal.hpp"
#include "printing.hpp" // IWYU pragma: keep

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <expected>
#include <ranges>
#include <string_view>
#include <vector>

namespace {

using mkatoms::Assignment;
using mkatoms::LineRefusalKind;

// Splits an assignment line, giving its assignments or the refusal.
std::expected<std::vector<Assignment>, LineRefusalKind> split(std::string_view line) {
    std::vector<Assignment> assignments;
    return mkatoms::split_assignments(line, assignments).transform([&assignments] {
        return assignments;
    });
}

} // namespace

TEST_CASE("assignments are split into variable and value") {
    CHECK(split("x=1 y=3") == std::vector<Assignment>{{"x", "1"}, {"y", "3"}});
}

TEST_CASE("a variable may be a term containing an equals sign") {
    CHECK(split("q(1,\"a=b\")=-7") == std::vector<Assignment>{{"q(1,\"a=b\")", "-7"}});
}

TEST_CASE("a space inside a variable's string does not separate assignments") {
    CHECK(split("s(\"a b\")=2 t=0") == std::vector<Assignment>{{"s(\"a b\")", "2"}, {"t", "0"}});
}

TEST_CASE("an empty assignment line has no assignments") {
    CHECK(split("").transform(std::ranges::size) == 0U);
}

TEST_CASE("malformed assignments are refused") {
    const std::string_view line =
        GENERATE("x=", "x=1a", "=1", "x", "x=1 ", " x=1", "x=1  y=3", "x==1", "x=--1", "x=-",
                 "x=1=2", "X=1", "x=+1", "f(=1", "x=1,y=3", "x =1", "x= 1", "x=1\ty=3", "x:1");
    CAPTURE(line);
    CHECK(split(line) == std::unexpected(LineRefusalKind::malformed_assignment));
}

TEST_CASE("splitting assignments replaces those held before") {
    std::vector<Assignment> assignments{{.variable = "stale", .value = "0"}};
    CHECK(mkatoms::split_assignments("x=1", assignments).has_value());
    CHECK(assignments == std::vector<Assignment>{{"x", "1"}});
}

TEST_CASE("a refused assignment line leaves no assignments") {
    std::vector<Assignment> assignments{{.variable = "stale", .value = "0"}};
    CHECK_FALSE(mkatoms::split_assignments("x=1 y=", assignments).has_value());
    CHECK(assignments.empty());
}
