#include "mkatoms/view.hpp"

#include "mkatoms/answer_set.hpp"
#include "mkatoms/entry.hpp"
#include "mkatoms/refusal.hpp"
#include "printing.hpp" // IWYU pragma: keep

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <rapidcheck.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

namespace {

using mkatoms::AnswerSet;
using mkatoms::Form;
using mkatoms::Marker;
using mkatoms::RefusalKind;
using mkatoms::TermRefusal;
using mkatoms::ViewOptions;
using mkatoms::Wrapping;

// The entry line of the answer set most tests render: an atom, a negated atom, and an atom with a
// string argument.
constexpr std::string_view entry_line = "a -d s(\"x y\")";

// Returns an answer set of a space-separated entry line and an assignment line, both well formed.
AnswerSet answer_set_of(std::string_view entries, std::string_view assignments = "") {
    AnswerSet answer_set;
    REQUIRE(answer_set.assign_entries(entries, mkatoms::Separator::space).has_value());
    REQUIRE(answer_set.assign_assignments(assignments).has_value());
    return answer_set;
}

// Returns the text that rendering an answer set, the k-th emitted, appends to an empty one.
std::expected<std::string, TermRefusal> rendered(const AnswerSet &answer_set, std::uint64_t k,
                                                 const ViewOptions &options) {
    std::string out;
    return mkatoms::render(answer_set, k, options, out).transform([&out] { return out; });
}

// Returns the text that stating no models appends to an empty one.
std::string no_models_rendered(const ViewOptions &options) {
    std::string out;
    mkatoms::render_no_models(options, out);
    return out;
}

// The view options of the meta-model of facts.
constexpr ViewOptions meta_model_of_facts{.form = Form::facts, .wrapping = Wrapping::meta_model};

// The most answer sets that the property renders.
constexpr std::size_t max_answer_sets = 5;

// The most atoms of a generated answer set.
constexpr std::size_t max_atoms = 6;

// The most arguments of a generated function term.
constexpr std::size_t max_arguments = 3;

// Generates containers of at most max elements, each from element.
template <typename Container>
rc::Gen<Container> at_most(std::size_t max,
                           const rc::Gen<typename Container::value_type> &element) {
    return rc::gen::mapcat(rc::gen::inRange<std::size_t>(0, max + 1), [element](std::size_t size) {
        return rc::gen::container<Container>(size, element);
    });
}

// Generates symbolic constants of lowercase letters.
rc::Gen<std::string> constant() {
    return rc::gen::nonEmpty(
        rc::gen::container<std::string>(rc::gen::inRange('a', static_cast<char>('z' + 1))));
}

// Generates the arguments of function terms: constants and integers.
rc::Gen<std::string> argument() {
    return rc::gen::oneOf(constant(),
                          rc::gen::map(rc::gen::arbitrary<std::int32_t>(),
                                       [](std::int32_t value) { return std::to_string(value); }));
}

// Generates atoms: constants and function terms, each perhaps strongly negated.
rc::Gen<std::string> atom() {
    return rc::gen::apply(
        [](const std::string &negation, const std::string &name,
           const std::vector<std::string> &arguments) {
            if (arguments.empty()) {
                return negation + name;
            }
            return negation + name + "(" +
                   (arguments | std::views::join_with(',') | std::ranges::to<std::string>()) + ")";
        },
        rc::gen::element(std::string{}, std::string{"-"}), constant(),
        at_most<std::vector<std::string>>(max_arguments, argument()));
}

// Returns the answer set whose entries are atoms, which must be well formed.
AnswerSet answer_set_of_atoms(const std::vector<std::string> &atoms) {
    AnswerSet answer_set;
    const std::string line = atoms | std::views::join_with(' ') | std::ranges::to<std::string>();
    RC_ASSERT(answer_set.assign_entries(line, mkatoms::Separator::space).has_value());
    return answer_set;
}

// Returns the lines of a text that ends each of them with a newline.
std::vector<std::string> lines_of(std::string_view text) {
    RC_ASSERT(text.ends_with('\n'));
    text.remove_suffix(1);
    return text | std::views::split('\n') |
           std::views::transform([](auto line) { return std::string{std::string_view{line}}; }) |
           std::ranges::to<std::vector>();
}

// Returns the lines of an answer set's plain view before its marker.
std::vector<std::string> plain_entry_lines(const AnswerSet &answer_set) {
    const std::expected<std::string, TermRefusal> plain = rendered(answer_set, 1, {});
    RC_ASSERT(plain.has_value());
    std::vector<std::string> lines = lines_of(*plain);
    RC_ASSERT(lines.back() == "::endmodel");
    lines.pop_back();
    return lines;
}

// Returns the facts view that plain entry lines give: each ended by a period, then the marker.
std::string facts_of(const std::vector<std::string> &entry_lines) {
    return (entry_lines |
            std::views::transform([](const std::string &line) { return line + ".\n"; }) |
            std::views::join | std::ranges::to<std::string>()) +
           "%%endmodel\n";
}

// Returns the meta-model that the plain entry lines of the k-th answer set give.
std::string meta_model_of(const std::vector<std::string> &entry_lines, std::uint64_t k) {
    return entry_lines | std::views::transform([k](const std::string &line) {
               return "holds_in(" + line + "," + std::to_string(k) + ")\n";
           }) |
           std::views::join | std::ranges::to<std::string>();
}

} // namespace

TEST_CASE("an answer set is written one entry per line, then its marker") {
    CHECK(rendered(answer_set_of(entry_line), 1, {}) == "a\n-d\ns(\"x y\")\n::endmodel\n");
}

TEST_CASE("facts are written one per line, then the facts marker") {
    CHECK(rendered(answer_set_of(entry_line), 1, {.form = Form::facts}) ==
          "a.\n-d.\ns(\"x y\").\n%%endmodel\n");
}

TEST_CASE("the meta-model writes each entry as holds_in(E,K) without a marker") {
    CHECK(rendered(answer_set_of(entry_line), 2, {.wrapping = Wrapping::meta_model}) ==
          "holds_in(a,2)\nholds_in(-d,2)\nholds_in(s(\"x y\"),2)\n");
}

TEST_CASE("the meta-model of facts writes each entry as a holds_in fact") {
    CHECK(rendered(answer_set_of(entry_line), 1, meta_model_of_facts) ==
          "holds_in(a,1).\nholds_in(neg(d),1).\nholds_in(s(\"x y\"),1).\n%%endmodel\n");
}

TEST_CASE("a negated function term is written neg(p(...)) in the meta-model of facts") {
    CHECK(rendered(answer_set_of("-p(1)"), 1, meta_model_of_facts) ==
          "holds_in(neg(p(1)),1).\n%%endmodel\n");
}

TEST_CASE("a negative integer is never rewritten as neg") {
    CHECK(rendered(answer_set_of("-3"), 1, meta_model_of_facts) == "holds_in(-3,1).\n%%endmodel\n");
}

TEST_CASE("an omitted marker is not written") {
    const auto [options, bytes] = GENERATE(table<ViewOptions, std::string_view>({
        {{.marker = Marker::omitted}, "a\n-d\ns(\"x y\")\n"},
        {{.form = Form::facts, .marker = Marker::omitted}, "a.\n-d.\ns(\"x y\").\n"},
        {{.form = Form::facts, .wrapping = Wrapping::meta_model, .marker = Marker::omitted},
         "holds_in(a,1).\nholds_in(neg(d),1).\nholds_in(s(\"x y\"),1).\n"},
    }));
    CAPTURE(bytes);
    CHECK(rendered(answer_set_of(entry_line), 1, options) == bytes);
}

TEST_CASE("assignments are written as clingcon_assignment atoms after the entries") {
    const auto [options, bytes] = GENERATE(table<ViewOptions, std::string_view>({
        {ViewOptions{}, "a\nclingcon_assignment(x,1)\n::endmodel\n"},
        {{.form = Form::facts}, "a.\nclingcon_assignment(x,1).\n%%endmodel\n"},
        {{.wrapping = Wrapping::meta_model},
         "holds_in(a,1)\nholds_in(clingcon_assignment(x,1),1)\n"},
    }));
    CAPTURE(bytes);
    CHECK(rendered(answer_set_of("a", "x=1"), 1, options) == bytes);
}

TEST_CASE("a shown term is written as it is in the plain view") {
    CHECK(rendered(answer_set_of("3 \"s\" (a,b)"), 1, {}) == "3\n\"s\"\n(a,b)\n::endmodel\n");
}

TEST_CASE("a shown term cannot be written as a fact") {
    CHECK(rendered(answer_set_of("3"), 1, {.form = Form::facts}) ==
          std::unexpected(TermRefusal{RefusalKind::shown_term_as_fact, "3"}));
}

TEST_CASE("the first shown term is the one refused as a fact") {
    CHECK(rendered(answer_set_of("a 3 \"s\""), 1, {.form = Form::facts}) ==
          std::unexpected(TermRefusal{RefusalKind::shown_term_as_fact, "3"}));
}

TEST_CASE("an answer set refused as facts appends nothing") {
    std::string out = "written before\n";
    REQUIRE_FALSE(mkatoms::render(answer_set_of("a 3"), 1, {.form = Form::facts}, out));
    CHECK(out == "written before\n");
}

TEST_CASE("an empty answer set is written as its marker alone") {
    CHECK(rendered(answer_set_of(""), 1, {}) == "::endmodel\n");
}

TEST_CASE("no models are stated in the form of the view") {
    const auto [options, bytes] = GENERATE(table<ViewOptions, std::string_view>({
        {ViewOptions{}, "*** no models found.\n"},
        {{.form = Form::facts}, "%*** no models found.\n"},
        {{.wrapping = Wrapping::meta_model}, "*** no models found.\n"},
        {{.form = Form::facts, .wrapping = Wrapping::meta_model, .marker = Marker::omitted},
         "%*** no models found.\n"},
    }));
    CAPTURE(bytes);
    CHECK(no_models_rendered(options) == bytes);
}

TEST_CASE("the views agree with one another") {
    REQUIRE(rc::check("the views agree with one another", [] {
        const auto answer_sets = *at_most<std::vector<std::vector<std::string>>>(
            max_answer_sets, at_most<std::vector<std::string>>(max_atoms, atom()));
        std::string meta_model;
        std::string meta_model_of_plain;
        for (const auto &[position, atoms] : std::views::enumerate(answer_sets)) {
            const AnswerSet answer_set = answer_set_of_atoms(atoms);
            const auto k = static_cast<std::uint64_t>(position) + 1;
            const std::vector<std::string> entry_lines = plain_entry_lines(answer_set);
            RC_ASSERT(rendered(answer_set, k, {.form = Form::facts}) == facts_of(entry_lines));
            RC_ASSERT(mkatoms::render(answer_set, k, {.wrapping = Wrapping::meta_model}, meta_model)
                          .has_value());
            meta_model_of_plain += meta_model_of(entry_lines, k);
        }
        RC_ASSERT(meta_model == meta_model_of_plain);
    }));
}
