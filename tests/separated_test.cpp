#include "assignment_reading.hpp"
#include "entry_reading.hpp"
#include "separated.hpp"

#include "mkatoms/assignment.hpp"
#include "mkatoms/entry.hpp"
#include "printing.hpp" // IWYU pragma: keep

#include <catch2/catch_test_macros.hpp>

#include <optional>
#include <string_view>
#include <vector>

namespace {

using mkatoms::Assignment;
using mkatoms::Entry;
using enum mkatoms::Separator;

// A keeper of elements that can be called only as an lvalue.
template <typename Element> struct LvalueKeeper {
    void operator()(const Element &element) &;
};

// A reader that takes its text as an rvalue, so that it may move from it.
using MovingReader = std::optional<Entry> (*)(std::string_view &&text);

} // namespace

TEST_CASE("a keeper callable only as an lvalue may keep elements") {
    STATIC_CHECK(
        requires(LvalueKeeper<Entry> keeper) { mkatoms::read_entries("a", space, keeper); });
    STATIC_CHECK(
        requires(LvalueKeeper<Assignment> keeper) { mkatoms::read_assignments("x=1", keeper); });
}

TEST_CASE("a reader that moves from its text is not an element reader") {
    STATIC_CHECK_FALSE(mkatoms::ElementReader<MovingReader, Entry>);
}

TEST_CASE("an element is kept only once the end of the line or a separator follows it") {
    std::vector<std::string_view> entries;
    const auto keep_entry = [&entries](const Entry &entry) { entries.push_back(entry.text); };
    CHECK_FALSE(mkatoms::read_entries("a 3x", space, keep_entry).has_value());
    CHECK(entries == std::vector<std::string_view>{"a"});

    std::vector<std::string_view> variables;
    const auto keep_assignment = [&variables](const Assignment &assignment) {
        variables.push_back(assignment.variable);
    };
    CHECK_FALSE(mkatoms::read_assignments("x=1a", keep_assignment).has_value());
    CHECK(variables.empty());
}
