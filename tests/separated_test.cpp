#include "assignment_reading.hpp"
#include "entry_reading.hpp"

#include "mkatoms/assignment.hpp"
#include "mkatoms/entry.hpp"
#include "printing.hpp"

#include <catch2/catch_test_macros.hpp>

#include <string_view>
#include <vector>

namespace {

using mkatoms::Assignment;
using mkatoms::Entry;
using enum mkatoms::Separator;

} // namespace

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
