#include "mkatoms/answer_set.hpp"

#include "mkatoms/assignment.hpp"
#include "mkatoms/cost.hpp"
#include "mkatoms/entry.hpp"
#include "mkatoms/refusal.hpp"
#include "printing.hpp" // IWYU pragma: keep

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <expected>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using mkatoms::AnswerSet;
using mkatoms::Assignment;
using mkatoms::Cost;
using mkatoms::Entry;
using mkatoms::LineRefusalKind;
using enum mkatoms::EntryKind;
using enum mkatoms::Separator;

// Returns the entries of an answer set.
std::vector<Entry> entries_of(const AnswerSet &answer_set) {
    return answer_set.entries() | std::ranges::to<std::vector>();
}

// Returns the assignments of an answer set.
std::vector<Assignment> assignments_of(const AnswerSet &answer_set) {
    return answer_set.assignments() | std::ranges::to<std::vector>();
}

// Returns an answer set holding the entries of a space-separated line, which must be well formed.
AnswerSet with_entries(std::string_view line) {
    AnswerSet answer_set;
    REQUIRE(answer_set.assign_entries(line, space).has_value());
    return answer_set;
}

// Returns the positional cost that weights spell, which must be well formed.
Cost positional(std::string_view weights) {
    std::expected<Cost, LineRefusalKind> cost = Cost::positional(weights);
    REQUIRE(cost.has_value());
    return *std::move(cost);
}

} // namespace

TEST_CASE("entries outlive the line they were read from") {
    AnswerSet answer_set;
    {
        std::string line = "a -b(\"x y\") 3";
        REQUIRE(answer_set.assign_entries(line, space).has_value());
        std::ranges::fill(line, '#');
    }
    CHECK(entries_of(answer_set) == std::vector<Entry>{{"a", positive_atom},
                                                       {"-b(\"x y\")", negated_atom},
                                                       {"3", shown_term}});
}

TEST_CASE("assignments outlive the line they were read from") {
    AnswerSet answer_set;
    {
        std::string line = "x=1 q(\"a b\")=-7";
        REQUIRE(answer_set.assign_assignments(line).has_value());
        std::ranges::fill(line, '#');
    }
    CHECK(assignments_of(answer_set) == std::vector<Assignment>{{"x", "1"}, {"q(\"a b\")", "-7"}});
}

TEST_CASE("a copy's entries view the copy's own storage") {
    AnswerSet original = with_entries("a b");
    const AnswerSet copy = original;
    original.clear();
    REQUIRE(original.assign_entries("z z", space).has_value());
    CHECK(entries_of(copy) == std::vector<Entry>{{"a", positive_atom}, {"b", positive_atom}});
}

TEST_CASE("a moved answer set keeps its entries") {
    AnswerSet source = with_entries("a b");
    const AnswerSet moved = std::move(source);
    source = with_entries("z z");
    CHECK(entries_of(moved) == std::vector<Entry>{{"a", positive_atom}, {"b", positive_atom}});
}

TEST_CASE("swapping answer sets exchanges their entries") {
    AnswerSet first = with_entries("a");
    AnswerSet second = with_entries("b c");
    std::swap(first, second);
    CHECK(entries_of(first) == std::vector<Entry>{{"b", positive_atom}, {"c", positive_atom}});
    CHECK(entries_of(second) == std::vector<Entry>{{"a", positive_atom}});
}

TEST_CASE("assigning entries replaces those held before") {
    AnswerSet answer_set = with_entries("a b");
    REQUIRE(answer_set.assign_entries("c", space).has_value());
    CHECK(entries_of(answer_set) == std::vector<Entry>{{"c", positive_atom}});
}

TEST_CASE("assigning assignments replaces those held before") {
    AnswerSet answer_set;
    REQUIRE(answer_set.assign_assignments("x=1 y=2").has_value());
    REQUIRE(answer_set.assign_assignments("z=3").has_value());
    CHECK(assignments_of(answer_set) == std::vector<Assignment>{{"z", "3"}});
}

TEST_CASE("clearing removes entries, assignments and cost") {
    AnswerSet answer_set = with_entries("a");
    REQUIRE(answer_set.assign_assignments("x=1").has_value());
    answer_set.assign_cost(positional("1"));
    answer_set.clear();
    CHECK(entries_of(answer_set).empty());
    CHECK(assignments_of(answer_set).empty());
    CHECK_FALSE(answer_set.cost().has_value());
}

TEST_CASE("an answer set has no cost until one is assigned") {
    AnswerSet answer_set = with_entries("a");
    CHECK_FALSE(answer_set.cost().has_value());
    answer_set.assign_cost(positional("1 0"));
    REQUIRE(answer_set.cost().has_value());
    CHECK(*answer_set.cost() == positional("1 0"));
}

TEST_CASE("a malformed entry line is refused and leaves no entries") {
    AnswerSet answer_set = with_entries("a b");
    CHECK(answer_set.assign_entries("c d(", space) ==
          std::unexpected(LineRefusalKind::malformed_entry));
    CHECK(entries_of(answer_set).empty());
}

TEST_CASE("a malformed assignment line is refused and leaves no assignments") {
    AnswerSet answer_set;
    REQUIRE(answer_set.assign_assignments("x=1").has_value());
    CHECK(answer_set.assign_assignments("y=2 z=") ==
          std::unexpected(LineRefusalKind::malformed_assignment));
    CHECK(assignments_of(answer_set).empty());
}
