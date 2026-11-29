#include "answer_set.hpp"

#include "entry.hpp"
#include "printing.hpp" // IWYU pragma: keep
#include "refusal.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cstddef>
#include <expected>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using mkatoms::AnswerSet;
using mkatoms::Entry;
using mkatoms::EntryKind;
using mkatoms::LineRefusalKind;
using mkatoms::Separator;
using enum mkatoms::EntryKind;
using enum mkatoms::Separator;

// An entry's text and kind, its text copied so that it outlives the answer set that read it.
using CopiedEntry = std::pair<std::string, EntryKind>;

// Returns the entries that an answer set reads from an entry line, or the line's refusal.
std::expected<std::vector<CopiedEntry>, LineRefusalKind> split(std::string_view line,
                                                               Separator separator) {
    AnswerSet answer_set;
    return answer_set.assign_entries(line, separator).transform([&answer_set] {
        return answer_set.entries() | std::views::transform([](const Entry &entry) {
                   return CopiedEntry{std::string{entry.text}, entry.kind};
               }) |
               std::ranges::to<std::vector>();
    });
}

} // namespace

TEST_CASE("an empty line has no entries") {
    CHECK(split("", space).transform(std::ranges::size) == 0U);
}

TEST_CASE("space-separated atoms are split") {
    CHECK(split("a b c", space) == std::vector<CopiedEntry>{{"a", positive_atom},
                                                            {"b", positive_atom},
                                                            {"c", positive_atom}});
}

TEST_CASE("comma-separated atoms are split") {
    CHECK(split("a, b", comma_space) ==
          std::vector<CopiedEntry>{{"a", positive_atom}, {"b", positive_atom}});
}

TEST_CASE("a comma inside parentheses does not split") {
    CHECK(split("f(1,2) g", space) ==
          std::vector<CopiedEntry>{{"f(1,2)", positive_atom}, {"g", positive_atom}});
    CHECK(split("f(1,2), g", comma_space) ==
          std::vector<CopiedEntry>{{"f(1,2)", positive_atom}, {"g", positive_atom}});
}

TEST_CASE("a space inside a string does not split") {
    CHECK(split("s(\"x y\") t", space) ==
          std::vector<CopiedEntry>{{"s(\"x y\")", positive_atom}, {"t", positive_atom}});
}

TEST_CASE("an escaped quote does not end a string") {
    CHECK(split("f(g(1),\"q\\\"z\")", space) ==
          std::vector<CopiedEntry>{{"f(g(1),\"q\\\"z\")", positive_atom}});
    CHECK(split("f(\"q\\\" z\") t", space) ==
          std::vector<CopiedEntry>{{"f(\"q\\\" z\")", positive_atom}, {"t", positive_atom}});
}

TEST_CASE("a strongly negated atom is a negated atom") {
    const std::string_view term = GENERATE("-d", "-p(1)");
    CHECK(split(term, space) == std::vector<CopiedEntry>{{std::string{term}, negated_atom}});
}

TEST_CASE("a negative integer is a shown term") {
    CHECK(split("-3", space) == std::vector<CopiedEntry>{{"-3", shown_term}});
}

TEST_CASE("tuples, strings, integers and infinities are shown terms") {
    const std::string_view term = GENERATE("(a,b)", "()", "(a,)", "\"x\"", "3", "#inf", "#sup");
    CHECK(split(term, space) == std::vector<CopiedEntry>{{std::string{term}, shown_term}});
}

TEST_CASE("malformed entries are refused") {
    const auto [line, separator] = GENERATE(table<std::string_view, Separator>({
        {"f(", space},     {"\"abc", space},     {"a  b", space},      {"A", space},
        {"f(1,)", space},  {"a,b", comma_space}, {"#nan", space},      {"a ", space},
        {" a", space},     {"a, ", comma_space}, {"a b", comma_space}, {"a, b", space},
        {"-", space},      {"--a", space},       {"-A", space},        {"-(a)", space},
        {"-\"x\"", space}, {"_", space},         {"3a", space},        {"f(1)(2)", space},
        {"(a)(b)", space}, {"\"x\"(1)", space},  {"#inf(1)", space},   {"#infinity", space},
        {"(,)", space},    {"(a,,)", space},     {"f(a,,b)", space},   {"a)", space},
        {"f(a))", space},  {"(a", space},        {"\"abc\\", space},   {"f( a)", space},
        {"a\tb", space},   {"\xc3\xa9", space},
    }));
    CAPTURE(line, separator);
    CHECK(split(line, separator) == std::unexpected(LineRefusalKind::malformed_entry));
}

TEST_CASE("deep nesting is scanned without recursion") {
    constexpr std::size_t depth = 100'000;
    const std::string line = (std::views::repeat(std::string_view{"f("}, depth) | std::views::join |
                              std::ranges::to<std::string>()) +
                             "a" + std::string(depth, ')');
    CHECK(split(line, space) == std::vector<CopiedEntry>{{line, positive_atom}});
}
