#include "mkatoms/assembler.hpp"

#include "assembling.hpp"
#include "mkatoms/cost.hpp"
#include "mkatoms/entry.hpp"
#include "mkatoms/event.hpp"
#include "printing.hpp"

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
using mkatoms::Selection;

// The weights of a cost, highest priority first.
using Weights = std::vector<std::int64_t>;

// The protocols by which a generated run reports its answer sets.
enum class Protocol : std::uint8_t {
    clingo,  // a cost with each answer set; the settled ones begin where the numbering restarts
    dlv,     // a cost with each improving answer set; the settled ones are brace lines without one
    zetesis, // every answer set settled, each with the optimal cost
};

// What a reported answer set is in its run.
enum class Role : std::uint8_t { improving, restatement, settled };

// An answer set that a generated run reports: its entry, its cost's weights, and its role.
struct Report {
    std::string text;
    Weights weights;
    Role role;
};

// A generated optimisation run: its protocol and its reports in order, before a proven optimum.
struct GeneratedRun {
    Protocol protocol;
    std::vector<Report> reports;
};

// How a generated run of improving answer sets ends: with the proof, or first with settled ones.
enum class Ending : std::uint8_t { proof, settled_answer_sets };

// The most priorities a generated cost has.
constexpr std::size_t max_priorities = 3;

// The range of generated weights, narrow so that generated costs often coincide.
constexpr std::int64_t lowest_weight = -3;
constexpr std::int64_t highest_weight = 3;

// The most restatements of one improving answer set.
constexpr std::size_t max_restatements = 2;

// The most settled answer sets besides the candidate's.
constexpr std::size_t max_other_optima = 3;

// Shows a generated run in a counterexample.
void showValue(const GeneratedRun &run, std::ostream &out) {
    constexpr std::array protocol_names{"clingo", "dlv", "zetesis"};
    constexpr std::array role_marks{"", " restated", " settled"};
    out << protocol_names.at(static_cast<std::size_t>(run.protocol)) << ':';
    for (const Report &report : run.reports) {
        out << ' ' << report.text << '[';
        std::ranges::copy(report.weights, std::ostream_iterator<std::int64_t>(out, " "));
        out << ']' << role_marks.at(static_cast<std::size_t>(report.role));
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

// Returns the texts of the optima other than the candidate: s0, s1, and so on.
std::vector<std::string> other_optima(std::size_t count) {
    return std::views::iota(std::size_t{0}, count) |
           std::views::transform([](std::size_t index) { return "s" + std::to_string(index); }) |
           std::ranges::to<std::vector>();
}

// Returns the reports of improving answer sets, a0, a1 and so on, each followed by restatements.
std::vector<Report> improving_reports(const std::vector<Weights> &costs,
                                      const std::vector<std::size_t> &restatements) {
    std::vector<Report> reports;
    for (std::size_t index = 0; index < costs.size(); ++index) {
        const std::string text = "a" + std::to_string(index);
        reports.push_back(Report{text, costs[index], Role::improving});
        reports.insert(reports.end(), restatements[index],
                       Report{text, costs[index], Role::restatement});
    }
    return reports;
}

// Returns settled reports of answer sets with the optimal weights, in order.
std::vector<Report> settled_reports(const std::vector<std::string> &texts, const Weights &optimum) {
    return texts | std::views::transform([&optimum](const std::string &text) {
               return Report{text, optimum, Role::settled};
           }) |
           std::ranges::to<std::vector>();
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
            return GeneratedRun{protocol, settled_reports(other_optima(optima), costs.back())};
        }
        const auto restatements = *rc::gen::container<std::vector<std::size_t>>(
            costs.size(), rc::gen::inRange<std::size_t>(0, max_restatements + 1));
        std::vector<Report> reports = improving_reports(costs, restatements);
        if (*rc::gen::element(Ending::proof, Ending::settled_answer_sets) == Ending::proof) {
            return GeneratedRun{protocol, std::move(reports)};
        }
        std::vector<std::string> texts =
            other_optima(*rc::gen::inRange<std::size_t>(0, max_other_optima + 1));
        const auto position =
            *rc::gen::inRange<std::ptrdiff_t>(0, static_cast<std::ptrdiff_t>(texts.size()) + 1);
        texts.insert(std::next(texts.begin(), position), reports.back().text);
        const std::vector<Report> settled = settled_reports(texts, costs.back());
        reports.insert(reports.end(), settled.begin(), settled.end());
        return GeneratedRun{protocol, std::move(reports)};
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
               return std::to_string(weights[index]) + "@" + std::to_string(weights.size() - index);
           }) |
           std::views::join_with(' ') | std::ranges::to<std::string>();
}

// Returns the events by which a run's protocol reports one of its answer sets.
Events report_events(const GeneratedRun &run, const Report &report, mkatoms::Event header) {
    if (run.protocol == Protocol::dlv) {
        return report.role == Role::settled ? brace(report.text)
                                            : brace(report.text, levelled_text(report.weights));
    }
    return Events{std::move(header), event::Entries{report.text, mkatoms::Separator::space},
                  cost_reported(Cost::positional(positional_text(report.weights)))};
}

// Returns the events of a generated run, ending with its proven optimum.
Events events_of(const GeneratedRun &run) {
    const auto first_settled = std::ranges::find(run.reports, Role::settled, &Report::role);
    Events events;
    for (auto report = run.reports.begin(); report != run.reports.end(); ++report) {
        const mkatoms::Event header = report == first_settled
                                          ? mkatoms::Event{event::SettledAnswersFollow{}}
                                          : mkatoms::Event{event::AnswerBegins{}};
        const Events reported = report_events(run, *report, header);
        events.insert(events.end(), reported.begin(), reported.end());
    }
    events.push_back(event::OptimumProven{});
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
    return run.reports | std::views::transform(&Report::text) | std::ranges::to<std::vector>();
}

// Returns the weights of the optimum a run proves.
Weights optimum_of(const GeneratedRun &run) { return run.reports.back().weights; }

// Returns the texts of the optima a run reports: its settled answer sets, or else its candidate.
Texts optima_of(const GeneratedRun &run) {
    Texts optima = run.reports | std::views::filter([&run](const Report &report) {
                       return report.weights == optimum_of(run);
                   }) |
                   std::views::transform(&Report::text) | std::ranges::to<std::vector>();
    std::ranges::sort(optima);
    const auto repeated = std::ranges::unique(optima);
    optima.erase(repeated.begin(), repeated.end());
    return optima;
}

// Returns the weights that a run reports for the answer set of a text.
Weights weights_of(const GeneratedRun &run, const std::string &text) {
    return std::ranges::find(run.reports, text, &Report::text)->weights;
}

// Whether every text of part occurs in whole, in the same order.
bool is_subsequence(const Texts &part, const Texts &whole) {
    const std::size_t matched = std::ranges::fold_left(
        whole, std::size_t{0}, [&part](std::size_t found, const std::string &text) {
            return found < part.size() && part[found] == text ? found + 1 : found;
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

TEST_CASE("every-reported selection emits each report in order") {
    REQUIRE(rc::check("every-reported selection emits each report in order", [] {
        const GeneratedRun run = *optimisation_run();
        RC_ASSERT(emitted(run, Selection::every_reported) == reported_texts(run));
    }));
}
