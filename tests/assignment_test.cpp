#include "answer_set.hpp"

#include "assignment.hpp"
#include "printing.hpp" // IWYU pragma: keep
#include "refusal.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <expected>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using mkatoms::AnswerSet;
using mkatoms::Assignment;
using mkatoms::LineRefusalKind;

// An assignment's variable and value, copied so that they outlive the answer set that read them.
using CopiedAssignment = std::pair<std::string, std::string>;

// Returns the assignments that an answer set reads from an assignment line, or the line's refusal.
std::expected<std::vector<CopiedAssignment>, LineRefusalKind> split(std::string_view line) {
    AnswerSet answer_set;
    return answer_set.assign_assignments(line).transform([&answer_set] {
        return answer_set.assignments() | std::views::transform([](const Assignment &assignment) {
                   return CopiedAssignment{std::string{assignment.variable},
                                           std::string{assignment.value}};
               }) |
               std::ranges::to<std::vector>();
    });
}

} // namespace

TEST_CASE("assignments are split into variable and value") {
    CHECK(split("x=1 y=3") == std::vector<CopiedAssignment>{{"x", "1"}, {"y", "3"}});
}

TEST_CASE("a variable may be a term containing an equals sign") {
    CHECK(split("q(1,\"a=b\")=-7") == std::vector<CopiedAssignment>{{"q(1,\"a=b\")", "-7"}});
}

TEST_CASE("a space inside a variable's string does not separate assignments") {
    CHECK(split("s(\"a b\")=2 t=0") ==
          std::vector<CopiedAssignment>{{"s(\"a b\")", "2"}, {"t", "0"}});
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
