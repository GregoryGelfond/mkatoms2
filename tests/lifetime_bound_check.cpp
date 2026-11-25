// Compiled by clang with -verify: each marked view must draw its diagnostic, and nothing else may.
#include "mkatoms/answer_set.hpp"
#include "mkatoms/cost.hpp"

#include <cstdint>
#include <optional>
#include <span>

namespace {

// Returns a cost that lives only as a temporary.
mkatoms::Cost temporary_cost() { return *mkatoms::Cost::positional("1 0"); }

// Returns an answer set that lives only as a temporary.
mkatoms::AnswerSet temporary_answer_set() { return mkatoms::AnswerSet{}; }

} // namespace

// Keeps views of temporaries past their end, each of which clang must diagnose.
void keep_views_of_temporaries();
void keep_views_of_temporaries() {
    // expected-warning@+1 {{will be destroyed at the end of the full-expression}}
    const std::span<const std::int64_t> weights = temporary_cost().weights();
    // expected-warning@+1 {{will be destroyed at the end of the full-expression}}
    const std::optional<mkatoms::Cost> &cost = temporary_answer_set().cost();
    // expected-warning@+1 {{will be destroyed at the end of the full-expression}}
    const auto entries = temporary_answer_set().entries();
    // expected-warning@+1 {{will be destroyed at the end of the full-expression}}
    const auto assignments = temporary_answer_set().assignments();
    static_cast<void>(weights);
    static_cast<void>(cost);
    static_cast<void>(entries);
    static_cast<void>(assignments);
}
