#include "answer_set.hpp"

#include "entry.hpp"
#include "printing.hpp" // IWYU pragma: keep

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_tostring.hpp>
#include <rapidcheck.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <ostream>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

namespace {

using mkatoms::AnswerSet;
using mkatoms::Entry;
using mkatoms::Separator;
using enum mkatoms::EntryKind;

// A generated term: its text and the kind of entry it is to be read as.
struct GeneratedTerm {
    std::string text;
    mkatoms::EntryKind kind;
};

// Shows a generated term in a counterexample.
void showValue(const GeneratedTerm &term, std::ostream &out) {
    out << term.text << " as " << Catch::Detail::stringify(term.kind);
}

// The deepest nesting of generated terms.
constexpr int max_depth = 3;

// The most terms a generated group holds.
constexpr int max_group_size = 4;

// The most underscores a generated symbol begins with.
constexpr int max_leading_underscores = 2;

// Generates symbols: underscores, a lowercase letter, then letters, digits, underscores and primes.
rc::Gen<std::string> symbol() {
    const std::string continuations =
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_'";
    return rc::gen::apply([](const std::string &underscores, char letter,
                             const std::string &rest) { return underscores + letter + rest; },
                          rc::gen::resize(max_leading_underscores,
                                          rc::gen::container<std::string>(rc::gen::just('_'))),
                          rc::gen::inRange('a', static_cast<char>('z' + 1)),
                          rc::gen::container<std::string>(rc::gen::elementOf(continuations)));
}

// Generates integers, negative ones included.
rc::Gen<std::string> integer() {
    return rc::gen::map(rc::gen::arbitrary<std::int64_t>(),
                        [](std::int64_t value) { return std::to_string(value); });
}

// Generates pieces of a string's inside: plain characters, escapes, spaces and separators.
rc::Gen<std::string> string_piece() {
    const auto plain =
        rc::gen::suchThat(rc::gen::character<char>(), [](char c) { return c != '"' && c != '\\'; });
    return rc::gen::oneOf(
        rc::gen::map(plain, [](char c) { return std::string(1, c); }),
        rc::gen::map(rc::gen::character<char>(), [](char c) { return std::string{'\\', c}; }),
        rc::gen::element(std::string{" "}, std::string{", "}, std::string{"\\\""}));
}

// Generates double-quoted strings.
rc::Gen<std::string> quoted() {
    return rc::gen::map(
        rc::gen::container<std::vector<std::string>>(string_piece()),
        [](const std::vector<std::string> &pieces) {
            return "\"" + (pieces | std::views::join | std::ranges::to<std::string>()) + "\"";
        });
}

// Generates positive atoms that are symbolic constants.
rc::Gen<GeneratedTerm> constant() {
    return rc::gen::map(symbol(), [](std::string text) {
        return GeneratedTerm{.text = std::move(text), .kind = positive_atom};
    });
}

// Generates strongly negated symbolic constants.
rc::Gen<GeneratedTerm> negated_constant() {
    return rc::gen::map(symbol(), [](const std::string &text) {
        return GeneratedTerm{.text = "-" + text, .kind = negated_atom};
    });
}

// Generates terms without parentheses.
rc::Gen<GeneratedTerm> leaf() {
    return rc::gen::oneOf(
        constant(), negated_constant(),
        rc::gen::map(integer(),
                     [](std::string text) {
                         return GeneratedTerm{.text = std::move(text), .kind = shown_term};
                     }),
        rc::gen::map(quoted(),
                     [](std::string text) {
                         return GeneratedTerm{.text = std::move(text), .kind = shown_term};
                     }),
        rc::gen::element(GeneratedTerm{.text = "#inf", .kind = shown_term},
                         GeneratedTerm{.text = "#sup", .kind = shown_term}));
}

// Generates the terms of a group, at most max_group_size of them.
rc::Gen<std::vector<GeneratedTerm>> group(const rc::Gen<GeneratedTerm> &term) {
    return rc::gen::mapcat(rc::gen::inRange(0, max_group_size + 1), [term](int size) {
        return rc::gen::container<std::vector<GeneratedTerm>>(static_cast<std::size_t>(size), term);
    });
}

// Returns the texts of terms joined by commas.
std::string comma_joined(const std::vector<GeneratedTerm> &terms) {
    return terms | std::views::transform(&GeneratedTerm::text) | std::views::join_with(',') |
           std::ranges::to<std::string>();
}

// Generates function terms, strongly negated or not, over arguments from term.
rc::Gen<GeneratedTerm> function(const rc::Gen<GeneratedTerm> &term) {
    return rc::gen::apply(
        [](const GeneratedTerm &name, const std::vector<GeneratedTerm> &arguments) {
            return GeneratedTerm{.text = name.text + "(" + comma_joined(arguments) + ")",
                                 .kind = name.kind};
        },
        rc::gen::oneOf(constant(), negated_constant()), group(term));
}

// Generates tuples of terms from term, a non-empty one perhaps with a trailing comma.
rc::Gen<GeneratedTerm> tuple(const rc::Gen<GeneratedTerm> &term) {
    return rc::gen::apply(
        [](const std::vector<GeneratedTerm> &terms, const std::string &ending) {
            const std::string close = terms.empty() ? ")" : ending;
            return GeneratedTerm{.text = "(" + comma_joined(terms) + close, .kind = shown_term};
        },
        group(term), rc::gen::element(std::string{")"}, std::string{",)"}));
}

// Generates terms nested at most depth deep.
rc::Gen<GeneratedTerm> term(int depth) {
    return std::ranges::fold_left(std::views::iota(0, depth), leaf(),
                                  [](const rc::Gen<GeneratedTerm> &inner, int /*level*/) {
                                      return rc::gen::oneOf(leaf(), function(inner), tuple(inner));
                                  });
}

// Returns the texts of generated terms joined by a separator.
std::string joined(const std::vector<GeneratedTerm> &generated, Separator separator) {
    const std::string between = separator == Separator::space ? " " : ", ";
    return generated | std::views::transform(&GeneratedTerm::text) |
           std::views::join_with(between) | std::ranges::to<std::string>();
}

// Returns generated terms as the entries splitting is to give.
std::vector<Entry> as_entries(const std::vector<GeneratedTerm> &generated) {
    return generated | std::views::transform([](const GeneratedTerm &term) {
               return Entry{.text = term.text, .kind = term.kind};
           }) |
           std::ranges::to<std::vector>();
}

} // namespace

TEST_CASE("splitting entries joined by a separator gives them back") {
    REQUIRE(rc::check("splitting entries joined by a separator gives them back", [] {
        const auto generated = *rc::gen::container<std::vector<GeneratedTerm>>(term(max_depth));
        for (const Separator separator : {Separator::space, Separator::comma_space}) {
            const std::string line = joined(generated, separator);
            AnswerSet answer_set;
            RC_ASSERT(answer_set.assign_entries(line, separator).has_value());
            RC_ASSERT(std::ranges::equal(answer_set.entries(), as_entries(generated)));
        }
    }));
}
