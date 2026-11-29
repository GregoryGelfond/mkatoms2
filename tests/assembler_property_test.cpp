#include "assembler.hpp"

#include "assembling.hpp"
#include "cost.hpp"
#include "entry.hpp"
#include "event.hpp"
#include "printing.hpp" // IWYU pragma: keep

#include <catch2/catch_test_macros.hpp>
#include <rapidcheck.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <iterator>
#include <ostream>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

namespace {

namespace event = mkatoms::event;
using mkatoms::Cost;
using mkatoms::Cue;
using mkatoms::Selection;

// The weights of a cost, highest priority first.
using Weights = std::vector<std::int64_t>;

// The protocols by which a generated run reports its answer sets.
enum class Protocol : std::uint8_t {
    clingo,  // a cost with each numbered answer set; other optima follow a restart or the candidate
    dlv,     // a cost with each improving answer set, perhaps restated; settled ones come without
    zetesis, // every answer set settled, each with the optimal cost
};

// What a reported answer set is in its run.
enum class Role : std::uint8_t { improving, restatement, another_optimum, settled };

// An answer set that a generated run reports: its entry, its cost's weights, and its role.
struct ReportedAnswerSet {
    std::string text;
    Weights weights;
    Role role;
};

// A generated optimisation run: its protocol, and the answer sets it reports before its proof.
struct GeneratedRun {
    Protocol protocol;
    std::vector<ReportedAnswerSet> answer_sets;
};

// How a generated run of improving answer sets ends: with the proof, or first with settled answer
// sets, or first with other optima under new numbers.
enum class Ending : std::uint8_t { proof, settled_answer_sets, other_optima };

// The most priorities a generated cost has.
constexpr std::size_t max_priorities = 3;

// The range of generated weights, narrow so that generated costs often coincide.
constexpr std::int64_t lowest_weight = -3;
constexpr std::int64_t highest_weight = 3;

// The most restatements of one improving answer set.
constexpr std::size_t max_restatements = 2;

// The most optima, besides the candidate, that a generated run lists.
constexpr std::size_t max_other_optima = 3;

// Shows a generated run in a counterexample.
void showValue(const GeneratedRun &run, std::ostream &out) {
    constexpr std::array protocol_names{"clingo", "dlv", "zetesis"};
    constexpr std::array role_marks{"", " restated", " another optimum", " settled"};
    out << protocol_names.at(static_cast<std::size_t>(run.protocol)) << ':';
    for (const ReportedAnswerSet &answer_set : run.answer_sets) {
        out << ' ' << answer_set.text << '[';
        std::ranges::copy(answer_set.weights, std::ostream_iterator<std::int64_t>(out, " "));
        out << ']' << role_marks.at(static_cast<std::size_t>(answer_set.role));
    }
}

// Generates the weights of distinct costs of one shape, worst first: at least one.
rc::Gen<std::vector<Weights>> improving_costs(std::size_t priorities) {
    return rc::gen::map(
        rc::gen::nonEmpty(rc::gen::container<std::vector<Weights>>(rc::gen::container<Weights>(
            priorities, rc::gen::inRange(lowest_weight, highest_weight + 1)))),
        [](std::vector<Weights> costs) {
            std::ranges::sort(costs, std::ranges::greater{});
            const auto repeated = std::ranges::unique(costs);
            costs.erase(repeated.begin(), repeated.end());
            return costs;
        });
}

// Returns texts made of a prefix and the numbers from 0, such as s0 and s1.
std::vector<std::string> numbered_texts(const std::string &prefix, std::size_t count) {
    return std::views::iota(std::size_t{0}, count) |
           std::views::transform(
               [&prefix](std::size_t index) { return prefix + std::to_string(index); }) |
           std::ranges::to<std::vector>();
}

// Returns the improving answer set with a number, followed by its restatements.
std::vector<ReportedAnswerSet> restated_answer_sets(std::size_t number, const Weights &weights,
                                                    std::size_t restatement_count) {
    const std::string text = "a" + std::to_string(number);
    return std::views::iota(std::size_t{0}, restatement_count + 1) |
           std::views::transform([&text, &weights](std::size_t position) {
               return ReportedAnswerSet{.text = text,
                                        .weights = weights,
                                        .role =
                                            position == 0 ? Role::improving : Role::restatement};
           }) |
           std::ranges::to<std::vector>();
}

// Returns the improving answer sets, a0, a1 and so on, each followed by its restatements.
std::vector<ReportedAnswerSet> improving_answer_sets(const std::vector<Weights> &costs,
                                                     const std::vector<std::size_t> &restatements) {
    return std::views::zip(std::views::iota(std::size_t{0}), costs, restatements) |
           std::views::transform([](const auto &improving) {
               const auto &[number, weights, restatement_count] = improving;
               return restated_answer_sets(number, weights, restatement_count);
           }) |
           std::views::join | std::ranges::to<std::vector>();
}

// Returns answer sets in a role with the optimal weights, in order.
std::vector<ReportedAnswerSet> optimal_answer_sets(const std::vector<std::string> &texts,
                                                   const Weights &optimum, Role role) {
    return texts | std::views::transform([&optimum, role](const std::string &text) {
               return ReportedAnswerSet{.text = text, .weights = optimum, .role = role};
           }) |
           std::ranges::to<std::vector>();
}

// Generates how often each improving answer set is restated, which only the DLV family does.
std::vector<std::size_t> restatement_counts(Protocol protocol, std::size_t improving) {
    if (protocol != Protocol::dlv) {
        return std::vector<std::size_t>(improving, 0);
    }
    return *rc::gen::container<std::vector<std::size_t>>(
        improving, rc::gen::inRange<std::size_t>(0, max_restatements + 1));
}

// Generates the texts of settled optima, s0, s1 and so on, with the candidate's among them.
std::vector<std::string> settled_texts(const std::string &candidate) {
    std::vector<std::string> texts =
        numbered_texts("s", *rc::gen::inRange<std::size_t>(0, max_other_optima + 1));
    const auto position =
        *rc::gen::inRange<std::ptrdiff_t>(0, static_cast<std::ptrdiff_t>(texts.size()) + 1);
    texts.insert(std::next(texts.begin(), position), candidate);
    return texts;
}

// Generates the answer sets that follow a run's candidate before its proof: none, settled ones,
// or, in the clingo protocol, other optima under new numbers.
std::vector<ReportedAnswerSet> ending_answer_sets(Protocol protocol, const std::string &candidate,
                                                  const Weights &optimum) {
    const Ending ending =
        protocol == Protocol::clingo
            ? *rc::gen::element(Ending::proof, Ending::settled_answer_sets, Ending::other_optima)
            : *rc::gen::element(Ending::proof, Ending::settled_answer_sets);
    switch (ending) {
    case Ending::proof:
        return {};
    case Ending::settled_answer_sets:
        return optimal_answer_sets(settled_texts(candidate), optimum, Role::settled);
    case Ending::other_optima:
        return optimal_answer_sets(
            numbered_texts("o", *rc::gen::inRange<std::size_t>(1, max_other_optima + 1)), optimum,
            Role::another_optimum);
    }
    std::unreachable();
}

// Generates an optimisation run of one protocol, whose optimum is then proven.
rc::Gen<GeneratedRun> optimisation_run() {
    return rc::gen::exec([] {
        const Protocol protocol =
            *rc::gen::element(Protocol::clingo, Protocol::dlv, Protocol::zetesis);
        const std::size_t priorities = *rc::gen::inRange<std::size_t>(1, max_priorities + 1);
        const std::vector<Weights> costs = *improving_costs(priorities);
        if (protocol == Protocol::zetesis) {
            const std::size_t optima = *rc::gen::inRange<std::size_t>(1, max_other_optima + 1);
            return GeneratedRun{.protocol = protocol,
                                .answer_sets = optimal_answer_sets(numbered_texts("s", optima),
                                                                   costs.back(), Role::settled)};
        }
        std::vector<ReportedAnswerSet> answer_sets =
            improving_answer_sets(costs, restatement_counts(protocol, costs.size()));
        const std::vector<ReportedAnswerSet> ending =
            ending_answer_sets(protocol, answer_sets.back().text, costs.back());
        answer_sets.insert(answer_sets.end(), ending.begin(), ending.end());
        return GeneratedRun{.protocol = protocol, .answer_sets = std::move(answer_sets)};
    });
}

// Returns the text of a positional cost, such as "1 0".
std::string positional_text(const Weights &weights) {
    return weights |
           std::views::transform([](std::int64_t weight) { return std::to_string(weight); }) |
           std::views::join_with(' ') | std::ranges::to<std::string>();
}

// Returns the text of a levelled cost, its highest level first, such as "1@2 0@1".
std::string levelled_text(const Weights &weights) {
    return std::views::iota(std::size_t{0}, weights.size()) |
           std::views::transform([&weights](std::size_t index) {
               return std::to_string(weights.at(index)) + "@" +
                      std::to_string(weights.size() - index);
           }) |
           std::views::join_with(' ') | std::ranges::to<std::string>();
}

// Returns the events by which a run's protocol reports one of its answer sets.
Events events_of_answer_set(const GeneratedRun &run, const ReportedAnswerSet &answer_set,
                            mkatoms::Event header) {
    if (run.protocol == Protocol::dlv) {
        return answer_set.role == Role::settled
                   ? brace(answer_set.text)
                   : brace(answer_set.text, levelled_text(answer_set.weights));
    }
    return Events{std::move(header),
                  event::Entries{.line = answer_set.text, .separator = mkatoms::Separator::space},
                  cost_reported(Cost::positional(positional_text(answer_set.weights)))};
}

// Returns the events of a generated run, ending with its proven optimum.
Events events_of(const GeneratedRun &run) {
    const auto first_settled = static_cast<std::size_t>(std::ranges::distance(
        run.answer_sets.begin(),
        std::ranges::find(run.answer_sets, Role::settled, &ReportedAnswerSet::role)));
    Events events = std::views::zip(std::views::iota(std::size_t{0}), run.answer_sets) |
                    std::views::transform([&run, first_settled](const auto &placed) {
                        const auto &[position, answer_set] = placed;
                        return events_of_answer_set(
                            run, answer_set,
                            position == first_settled ? mkatoms::Event{Cue::settled_answers_follow}
                                                      : mkatoms::Event{Cue::answer_begins});
                    }) |
                    std::views::join | std::ranges::to<Events>();
    events.emplace_back(Cue::optimum_proven);
    return events;
}

// Returns the entries of each answer set a run emits under a selection, which must conclude.
Texts emitted(const GeneratedRun &run, Selection selection) {
    RecordingSink sink;
    mkatoms::Assembler assembler{selection, sink};
    const auto outcome = assemble(assembler, events_of(run));
    RC_ASSERT(outcome.has_value());
    RC_ASSERT(outcome->status == mkatoms::Status::conclusive);
    return sink.texts();
}

// Returns the texts of the answer sets a run reports, in order.
Texts reported_texts(const GeneratedRun &run) {
    return run.answer_sets | std::views::transform(&ReportedAnswerSet::text) |
           std::ranges::to<std::vector>();
}

// Returns the weights of the optimum a run proves.
Weights optimum_of(const GeneratedRun &run) { return run.answer_sets.back().weights; }

// Returns the texts of the optima a run reports: its answer sets with the optimal cost, each once.
Texts optima_of(const GeneratedRun &run) {
    Texts optima = run.answer_sets |
                   std::views::filter([&run](const ReportedAnswerSet &answer_set) {
                       return answer_set.weights == optimum_of(run);
                   }) |
                   std::views::transform(&ReportedAnswerSet::text) | std::ranges::to<std::vector>();
    std::ranges::sort(optima);
    const auto repeated = std::ranges::unique(optima);
    optima.erase(repeated.begin(), repeated.end());
    return optima;
}

// Returns the weights that a run reports for the answer set of a text.
Weights weights_of(const GeneratedRun &run, const std::string &text) {
    return std::ranges::find(run.answer_sets, text, &ReportedAnswerSet::text)->weights;
}

// Whether every text of part occurs in whole, in the same order.
bool is_subsequence(const Texts &part, const Texts &whole) {
    const std::size_t matched = std::ranges::fold_left(
        whole, std::size_t{0}, [&part](std::size_t found, const std::string &text) {
            return found < part.size() && part.at(found) == text ? found + 1 : found;
        });
    return matched == part.size();
}

} // namespace

TEST_CASE("the optimal emissions are a subsequence of the every-reported emissions") {
    REQUIRE(
        rc::check("the optimal emissions are a subsequence of the every-reported emissions", [] {
            const GeneratedRun run = *optimisation_run();
            RC_ASSERT(is_subsequence(emitted(run, Selection::optimal),
                                     emitted(run, Selection::every_reported)));
        }));
}

TEST_CASE("all emitted optima share one cost") {
    REQUIRE(rc::check("all emitted optima share one cost", [] {
        const GeneratedRun run = *optimisation_run();
        const Texts optimal = emitted(run, Selection::optimal);
        RC_ASSERT(!optimal.empty());
        RC_ASSERT(std::ranges::all_of(optimal, [&run](const std::string &text) {
            return weights_of(run, text) == optimum_of(run);
        }));
    }));
}

TEST_CASE("each optimum the run reports is emitted exactly once") {
    REQUIRE(rc::check("each optimum the run reports is emitted exactly once", [] {
        const GeneratedRun run = *optimisation_run();
        const Texts optimal = emitted(run, Selection::optimal);
        RC_ASSERT(std::ranges::all_of(optima_of(run), [&optimal](const std::string &text) {
            return std::ranges::count(optimal, text) == 1;
        }));
    }));
}

TEST_CASE("every-reported selection emits each reported answer set in order") {
    REQUIRE(rc::check("every-reported selection emits each reported answer set in order", [] {
        const GeneratedRun run = *optimisation_run();
        RC_ASSERT(emitted(run, Selection::every_reported) == reported_texts(run));
    }));
}
