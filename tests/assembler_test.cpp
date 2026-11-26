#include "mkatoms/assembler.hpp"

#include "assembling.hpp"
#include "mkatoms/answer_set.hpp"
#include "mkatoms/cost.hpp"
#include "mkatoms/entry.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/io.hpp"
#include "mkatoms/refusal.hpp"
#include "printing.hpp" // IWYU pragma: keep

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cerrno>
#include <expected>
#include <initializer_list>
#include <ranges>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace {

namespace event = mkatoms::event;
using mkatoms::AnswerSet;
using mkatoms::Assembler;
using mkatoms::AssemblyFailure;
using mkatoms::Cost;
using mkatoms::Event;
using mkatoms::IoFailure;
using mkatoms::LineRefusalKind;
using mkatoms::Outcome;
using mkatoms::Selection;
using mkatoms::Status;
using enum mkatoms::Separator;

// Fails to take any answer set, as a closed output stream does.
class ClosedSink final : public mkatoms::AnswerSink {
  public:
    // Refuses an answer set with an I/O failure.
    [[nodiscard]] std::expected<void, AssemblyFailure>
    accept(const AnswerSet & /*answer_set*/) override {
        return std::unexpected<AssemblyFailure>{
            IoFailure{.act = IoFailure::Act::write_output, .error_number = EBADF}};
    }
};

// What assembling events gave: the entries of each answer set emitted, and the outcome or failure.
struct Assembled {
    Texts texts;
    std::expected<Outcome, AssemblyFailure> outcome;
};

// Assembles stretches of events in order under a selection, as far as the first failure.
Assembled run(Selection selection, std::initializer_list<Events> stretches) {
    RecordingSink sink;
    Assembler assembler{selection, sink};
    std::expected<Outcome, AssemblyFailure> outcome =
        assemble(assembler, stretches | std::views::join);
    return Assembled{.texts = sink.texts(), .outcome = std::move(outcome)};
}

// Returns stretches of events joined in order.
Events joined(std::initializer_list<Events> stretches) {
    return stretches | std::views::join | std::ranges::to<Events>();
}

// Consumes events that must each be accepted.
void consume_accepted(Assembler &assembler, const Events &events) {
    for (const Event &event : events) {
        REQUIRE(assembler.consume(event).has_value());
    }
}

// Returns a stretch of one event reporting a positional cost, such as "1 0".
Events cost(std::string_view weights) { return ev(cost_reported(Cost::positional(weights))); }

} // namespace

TEST_CASE("an assembly failure cannot be made from a refusal kind") {
    STATIC_REQUIRE_FALSE(std::is_constructible_v<mkatoms::AssemblyFailure, mkatoms::RefusalKind>);
    STATIC_REQUIRE_FALSE(
        std::is_constructible_v<mkatoms::AssemblyFailure, mkatoms::ShownTermAsFact>);
}

TEST_CASE("rule 1: answer sets without costs are emitted when complete") {
    RecordingSink sink;
    Assembler assembler{Selection::optimal, sink};
    consume_accepted(assembler, answer("a"));
    CHECK(sink.texts().empty());
    consume_accepted(assembler, answer("b"));
    CHECK(sink.texts() == Texts{"a"});
    consume_accepted(assembler, ev(event::Satisfiable{}));
    CHECK(sink.texts() == Texts{"a", "b"});
    CHECK(assembler.finish() == Outcome{Status::conclusive, 2});
}

TEST_CASE("rule 2: settled answer sets drop the candidate and are emitted as reported") {
    const Assembled assembled =
        run(Selection::optimal, {answer("a", "1 1"), answer("b", "1 0"), settled("b", "1 0"),
                                 answer("c", "1 0"), ev(event::OptimumProven{})});
    CHECK(assembled.texts == Texts{"b", "c"});
    CHECK(assembled.outcome == Outcome{Status::conclusive, 2});
}

TEST_CASE("rule 2: a cost-less brace answer after costs is settled") {
    const Assembled assembled = run(Selection::optimal, {brace("a", "1@1"), brace("a"), brace("b"),
                                                         ev(event::OptimumProven{})});
    CHECK(assembled.texts == Texts{"a", "b"});
    CHECK(assembled.outcome == Outcome{Status::conclusive, 2});
}

TEST_CASE("rule 2: zetesis's tied optima are settled and each emitted once") {
    const Assembled assembled = run(
        Selection::optimal, {settled("a", "1 0"), answer("b", "1 0"), ev(event::OptimumProven{})});
    CHECK(assembled.texts == Texts{"a", "b"});
    CHECK(assembled.outcome == Outcome{Status::conclusive, 2});
}

TEST_CASE("settled answer sets without a proof leave optimality unproven") {
    const Assembled assembled =
        run(Selection::optimal, {settled("a", "1"), answer("b", "1"), ev(event::Satisfiable{}),
                                 ev(event::SearchStoppedAtLimit{})});
    CHECK(assembled.texts == Texts{"a", "b"});
    CHECK(assembled.outcome == Outcome{Status::optimality_unproven, 2});
}

TEST_CASE("another optimum without a proof leaves optimality unproven") {
    const Assembled assembled =
        run(Selection::optimal, {answer("a", "2"), answer("b", "2"), ev(event::Satisfiable{}),
                                 ev(event::SearchStoppedAtLimit{})});
    CHECK(assembled.texts == Texts{"a", "b"});
    CHECK(assembled.outcome == Outcome{Status::optimality_unproven, 2});
}

TEST_CASE("rule 3: a strictly better cost replaces the candidate") {
    const Assembled assembled =
        run(Selection::optimal, {answer("a", "2"), answer("b", "1"), ev(event::OptimumProven{})});
    CHECK(assembled.texts == Texts{"b"});
    CHECK(assembled.outcome == Outcome{Status::conclusive, 1});
}

TEST_CASE("an ignorable event between answer sets changes nothing") {
    const Assembled assembled =
        run(Selection::optimal, {answer("a", "2"), ev(event::Ignorable{}), answer("b", "1"),
                                 ev(event::Ignorable{}), ev(event::OptimumProven{})});
    CHECK(assembled.texts == Texts{"b"});
    CHECK(assembled.outcome == Outcome{Status::conclusive, 1});
}

TEST_CASE("rule 4: an equal cost without an answer header restates the candidate") {
    const Assembled assembled =
        run(Selection::optimal,
            {brace("a", "0@2 2@1"), brace("a", "0@2 2@1"), ev(event::OptimumProven{})});
    CHECK(assembled.texts == Texts{"a"});
    CHECK(assembled.outcome == Outcome{Status::conclusive, 1});
}

TEST_CASE("rule 4: an equal cost under a new answer number is another optimum") {
    const Assembled assembled =
        run(Selection::optimal,
            {answer("a", "2"), answer("b", "1"), answer("c", "1"), ev(event::OptimumProven{})});
    CHECK(assembled.texts == Texts{"b", "c"});
    CHECK(assembled.outcome == Outcome{Status::conclusive, 2});
}

TEST_CASE("optima under new answer numbers are each emitted once") {
    const Assembled assembled =
        run(Selection::optimal,
            {answer("a", "1"), answer("b", "1"), answer("c", "1"), ev(event::OptimumProven{})});
    CHECK(assembled.texts == Texts{"a", "b", "c"});
    CHECK(assembled.outcome == Outcome{Status::conclusive, 3});
}

TEST_CASE("a worse cost on a settled answer set is refused") {
    const Assembled at_restart =
        run(Selection::optimal, {answer("a", "1"), settled("b", "2"), ev(event::OptimumProven{})});
    CHECK(at_restart.texts == Texts{});
    CHECK(at_restart.outcome == refused(LineRefusalKind::cost_worsened));
    const Assembled after_restart =
        run(Selection::optimal, {settled("a", "1"), answer("b", "2"), ev(event::OptimumProven{})});
    CHECK(after_restart.texts == Texts{"a"});
    CHECK(after_restart.outcome == refused(LineRefusalKind::cost_worsened));
    const Assembled after_tie =
        run(Selection::optimal,
            {answer("a", "1"), answer("b", "1"), answer("c", "2"), ev(event::OptimumProven{})});
    CHECK(after_tie.texts == Texts{"a", "b"});
    CHECK(after_tie.outcome == refused(LineRefusalKind::cost_worsened));
}

TEST_CASE("rule 5: a worse cost is refused") {
    const Assembled assembled =
        run(Selection::optimal, {answer("a", "2"), answer("b", "3"), answer("c", "1")});
    CHECK(assembled.texts == Texts{});
    CHECK(assembled.outcome == refused(LineRefusalKind::cost_worsened));
}

TEST_CASE("a refusal of a cost comes at the line that completes its answer set") {
    RecordingSink sink;
    Assembler assembler{Selection::optimal, sink};
    consume_accepted(assembler, answer("a", "2"));
    consume_accepted(assembler, answer("b", "3"));
    CHECK(assembler.consume(event::AnswerBegins{}) == refused(LineRefusalKind::cost_worsened));
}

TEST_CASE("a cost of another shape is refused") {
    const auto [first, second] = GENERATE(table<Events, Events>({
        {answer("a", "1 0"), answer("b", "0")},
        {answer("a", "1"), answer("b", "1 0")},
        {brace("a", "1@2"), brace("b", "1@1")},
        {answer("a", "1 0"), settled("b", "1")},
    }));
    const Assembled assembled =
        run(Selection::optimal, {first, second, ev(event::OptimumProven{})});
    CHECK(assembled.texts == Texts{});
    CHECK(assembled.outcome == refused(LineRefusalKind::cost_shape_changed));
}

TEST_CASE("a better cost after a settled answer set is refused") {
    const Assembled from_braces =
        run(Selection::optimal,
            {brace("a", "1@1"), brace("a"), brace("b", "0@1"), ev(event::OptimumProven{})});
    CHECK(from_braces.texts == Texts{"a"});
    CHECK(from_braces.outcome == refused(LineRefusalKind::better_after_settled));
    const Assembled from_headers =
        run(Selection::optimal, {settled("a", "2"), answer("b", "1"), ev(event::OptimumProven{})});
    CHECK(from_headers.texts == Texts{"a"});
    CHECK(from_headers.outcome == refused(LineRefusalKind::better_after_settled));
    const Assembled after_tie =
        run(Selection::optimal,
            {answer("a", "2"), answer("b", "2"), answer("c", "1"), ev(event::OptimumProven{})});
    CHECK(after_tie.texts == Texts{"a", "b"});
    CHECK(after_tie.outcome == refused(LineRefusalKind::better_after_settled));
}

TEST_CASE("a second cost for one answer set is refused as unsupported") {
    const Assembled assembled = run(Selection::optimal, {answer("a", "2"), cost("1")});
    CHECK(assembled.outcome == refused(LineRefusalKind::unsupported_mode));
}

TEST_CASE("rule 6: SATISFIABLE then an exhausted search proves the candidate") {
    RecordingSink sink;
    Assembler assembler{Selection::optimal, sink};
    consume_accepted(assembler, answer("a", "2"));
    consume_accepted(assembler, answer("b", "1"));
    consume_accepted(assembler, ev(event::Satisfiable{}));
    CHECK(sink.texts() == Texts{});
    consume_accepted(assembler, ev(event::SearchExhausted{}));
    CHECK(sink.texts() == Texts{"b"});
    CHECK(assembler.finish() == Outcome{Status::conclusive, 1});
}

TEST_CASE("rule 6: a proven optimum emits the candidate at once") {
    RecordingSink sink;
    Assembler assembler{Selection::optimal, sink};
    consume_accepted(assembler, answer("a", "2"));
    CHECK(sink.texts() == Texts{});
    consume_accepted(assembler, ev(event::OptimumProven{}));
    CHECK(sink.texts() == Texts{"a"});
    CHECK(assembler.finish() == Outcome{Status::conclusive, 1});
}

TEST_CASE("an exhausted search after UNKNOWN proves nothing") {
    RecordingSink sink;
    Assembler assembler{Selection::optimal, sink};
    consume_accepted(assembler, answer("a", "2"));
    consume_accepted(assembler, ev(event::Unknown{}));
    consume_accepted(assembler, ev(event::SearchExhausted{}));
    CHECK(sink.texts() == Texts{});
    CHECK(assembler.finish() == Outcome{Status::unknown, 1});
    CHECK(sink.texts() == Texts{"a"});
}

TEST_CASE("rule 7: a candidate pending at the end is emitted as unproven") {
    const Assembled assembled = run(Selection::optimal, {answer("a", "2"), ev(event::Satisfiable{}),
                                                         ev(event::SearchStoppedAtLimit{})});
    CHECK(assembled.texts == Texts{"a"});
    CHECK(assembled.outcome == Outcome{Status::optimality_unproven, 1});
}

TEST_CASE("an optimum proven without any cost is refused as unsupported") {
    const Assembled assembled =
        run(Selection::optimal, {answer("a"), answer("b"), ev(event::OptimumProven{})});
    CHECK(assembled.texts == Texts{"a", "b"});
    CHECK(assembled.outcome == refused(LineRefusalKind::unsupported_mode));
}

TEST_CASE("an optimisation statistic without any cost is refused as unsupported") {
    const Assembled assembled = run(Selection::optimal, {answer("a"), ev(event::Satisfiable{}),
                                                         ev(event::OptimisationReported{})});
    CHECK(assembled.texts == Texts{"a"});
    CHECK(assembled.outcome == refused(LineRefusalKind::unsupported_mode));
}

TEST_CASE("a run that did not optimise its costs is refused as unsupported") {
    const Assembled assembled =
        run(Selection::optimal,
            {answer("a", "5"), ev(event::OptimumProven{}), ev(event::CostsNotOptimised{})});
    CHECK(assembled.texts == Texts{"a"});
    CHECK(assembled.outcome == refused(LineRefusalKind::unsupported_mode));
}

TEST_CASE("a satisfiable conclusion with no answer set before it is refused") {
    const Selection selection = GENERATE(Selection::optimal, Selection::every_reported);
    CAPTURE(selection);
    CHECK(run(selection, {ev(event::Satisfiable{})}).outcome ==
          refused(LineRefusalKind::unsupported_mode));
}

TEST_CASE("an optimum proven as the conclusion with no answer set before it is refused") {
    const Selection selection = GENERATE(Selection::optimal, Selection::every_reported);
    CAPTURE(selection);
    CHECK(run(selection, {ev(event::OptimumProven{})}).outcome ==
          refused(LineRefusalKind::unsupported_mode));
}

TEST_CASE("an optimum proved after UNKNOWN is not a conclusion") {
    const Selection selection = GENERATE(Selection::optimal, Selection::every_reported);
    CAPTURE(selection);
    CHECK(run(selection, {ev(event::Unknown{}), ev(event::OptimumProven{})}).outcome ==
          Outcome{Status::unknown, 0});
}

TEST_CASE("every-reported selection emits an answer set each time it is reported") {
    const Assembled assembled =
        run(Selection::every_reported, {answer("a", "1 1"), answer("b", "1 0"), settled("b", "1 0"),
                                        answer("c", "1 0"), ev(event::OptimumProven{})});
    CHECK(assembled.texts == Texts{"a", "b", "b", "c"});
    CHECK(assembled.outcome == Outcome{Status::conclusive, 4});
}

TEST_CASE("every-reported selection emits a worse cost without refusing") {
    const Assembled assembled =
        run(Selection::every_reported,
            {answer("a", "2"), answer("b", "3"), answer("c", "1"), ev(event::OptimumProven{})});
    CHECK(assembled.texts == Texts{"a", "b", "c"});
    CHECK(assembled.outcome == Outcome{Status::conclusive, 3});
}

TEST_CASE("every-reported selection accepts an optimum proven without costs") {
    const Assembled assembled =
        run(Selection::every_reported, {answer("a"), answer("b"), ev(event::OptimumProven{})});
    CHECK(assembled.texts == Texts{"a", "b"});
    CHECK(assembled.outcome == Outcome{Status::conclusive, 2});
}

TEST_CASE("every-reported selection refuses no answer set by the selection rules") {
    const auto [events, emitted] = GENERATE(table<Events, Texts>({
        {joined({answer("a", "1 0"), answer("b", "0"), ev(event::OptimumProven{})}),
         Texts{"a", "b"}},
        {joined({brace("a", "1@1"), brace("a"), brace("b", "0@1"), ev(event::OptimumProven{})}),
         Texts{"a", "a", "b"}},
        {joined({answer("a"), ev(event::Satisfiable{}), ev(event::OptimisationReported{})}),
         Texts{"a"}},
        {joined({answer("a", "2"), cost("1"), ev(event::OptimumProven{})}), Texts{"a"}},
        {joined({answer("a", "5"), ev(event::OptimumProven{}), ev(event::CostsNotOptimised{})}),
         Texts{"a"}},
    }));
    CAPTURE(events);
    const Assembled assembled = run(Selection::every_reported, {events});
    CHECK(assembled.texts == emitted);
    CHECK(assembled.outcome == Outcome{Status::conclusive, emitted.size()});
}

TEST_CASE("every-reported selection emits a proven candidate once") {
    const Assembled assembled =
        run(Selection::every_reported, {answer("a", "2"), ev(event::OptimumProven{})});
    CHECK(assembled.texts == Texts{"a"});
    CHECK(assembled.outcome == Outcome{Status::conclusive, 1});
}

TEST_CASE("every-reported selection leaves an unproven optimum unproven") {
    const Assembled assembled =
        run(Selection::every_reported,
            {answer("a", "2"), ev(event::Satisfiable{}), ev(event::SearchStoppedAtLimit{})});
    CHECK(assembled.texts == Texts{"a"});
    CHECK(assembled.outcome == Outcome{Status::optimality_unproven, 1});
}

TEST_CASE("distinct optima that print alike are both emitted") {
    const Assembled assembled = run(Selection::optimal, {brace("a", "1@1"), brace("a"), brace("a"),
                                                         ev(event::OptimumProven{})});
    CHECK(assembled.texts == Texts{"a", "a"});
    CHECK(assembled.outcome == Outcome{Status::conclusive, 2});
}

TEST_CASE("an answer header with no entry line is truncated") {
    const Assembled assembled = run(Selection::optimal, {answer("a"), ev(event::AnswerBegins{})});
    CHECK(assembled.texts == Texts{"a"});
    CHECK(assembled.outcome == Outcome{Status::truncated, 1});
}

TEST_CASE("an assignment header with no assignment line is truncated") {
    const Assembled assembled =
        run(Selection::optimal, {answer("a"), ev(event::AssignmentsFollow{})});
    CHECK(assembled.texts == Texts{});
    CHECK(assembled.outcome == Outcome{Status::truncated, 0});
}

TEST_CASE("UNKNOWN is inconclusive") {
    const Assembled assembled = run(Selection::optimal, {answer("a"), ev(event::Unknown{})});
    CHECK(assembled.texts == Texts{"a"});
    CHECK(assembled.outcome == Outcome{Status::unknown, 1});
}

TEST_CASE("a search cut short is inconclusive") {
    const Assembled assembled = run(
        Selection::optimal, {answer("a"), ev(event::Satisfiable{}), ev(event::SearchCutShort{})});
    CHECK(assembled.texts == Texts{"a"});
    CHECK(assembled.outcome == Outcome{Status::cut_short, 1});
}

TEST_CASE("a search stopped at its limit stays conclusive") {
    const Assembled assembled = run(Selection::optimal, {answer("a"), ev(event::Satisfiable{}),
                                                         ev(event::SearchStoppedAtLimit{})});
    CHECK(assembled.texts == Texts{"a"});
    CHECK(assembled.outcome == Outcome{Status::conclusive, 1});
}

TEST_CASE("an unsatisfiable run emits nothing and is conclusive") {
    const Assembled assembled = run(Selection::optimal, {ev(event::Unsatisfiable{})});
    CHECK(assembled.texts == Texts{});
    CHECK(assembled.outcome == Outcome{Status::conclusive, 0});
}

TEST_CASE("a run with no conclusion is inconclusive") {
    const Assembled assembled = run(Selection::optimal, {answer("a")});
    CHECK(assembled.texts == Texts{"a"});
    CHECK(assembled.outcome == Outcome{Status::no_conclusion, 1});
}

TEST_CASE("the first status that applies is the run's") {
    const auto [events, status] = GENERATE(table<Events, Status>({
        {Events{event::Unknown{}, event::AnswerBegins{}}, Status::truncated},
        {Events{event::Unknown{}, event::SearchCutShort{}}, Status::unknown},
        {Events{event::SearchCutShort{}}, Status::cut_short},
        {joined({answer("a", "2"), ev(event::Satisfiable{}), ev(event::SearchCutShort{})}),
         Status::cut_short},
        {answer("a", "2"), Status::no_conclusion},
        {joined({answer("a", "2"), ev(event::Satisfiable{})}), Status::optimality_unproven},
        {joined({answer("a"), ev(event::Satisfiable{})}), Status::conclusive},
    }));
    CAPTURE(events);
    CHECK(run(Selection::optimal, {events}).outcome.transform([](const Outcome &outcome) {
        return outcome.status;
    }) == status);
}

TEST_CASE("a malformed entry line is refused") {
    const Selection selection = GENERATE(Selection::optimal, Selection::every_reported);
    CAPTURE(selection);
    CHECK(run(selection, {answer("a("), ev(event::Satisfiable{})}).outcome ==
          refused(LineRefusalKind::malformed_entry));
}

TEST_CASE("a malformed brace line is refused after the answer set before it completes") {
    const Assembled assembled = run(Selection::optimal, {brace("a"), brace("b(")});
    CHECK(assembled.texts == Texts{"a"});
    CHECK(assembled.outcome == refused(LineRefusalKind::malformed_entry));
}

TEST_CASE("a malformed assignment line is refused") {
    CHECK(run(Selection::optimal,
              {answer("a"), ev(event::AssignmentsFollow{}), ev(event::Assignments{"x="})})
              .outcome == refused(LineRefusalKind::malformed_assignment));
}

TEST_CASE("an answer set keeps its assignments") {
    RecordingSink sink;
    Assembler assembler{Selection::optimal, sink};
    consume_accepted(assembler, answer("a"));
    consume_accepted(assembler, Events{event::AssignmentsFollow{}, event::Assignments{"x=1 y=3"},
                                       event::Satisfiable{}});
    CHECK(sink.texts() == Texts{"a"});
    CHECK(sink.assignment_texts() == Texts{"x=1 y=3"});
}

TEST_CASE("an answer set keeps what its lines held after they are gone") {
    RecordingSink sink;
    Assembler assembler{Selection::optimal, sink};
    std::string entry_line = "a -b(\"x y\")";
    std::string assignment_line = "x=1";
    consume_accepted(assembler,
                     Events{event::AnswerBegins{},
                            event::Entries{.line = entry_line, .separator = space},
                            event::AssignmentsFollow{}, event::Assignments{assignment_line}});
    consume_accepted(assembler, cost("2"));
    std::ranges::fill(entry_line, '#');
    std::ranges::fill(assignment_line, '#');
    consume_accepted(assembler, ev(event::OptimumProven{}));
    CHECK(sink.texts() == Texts{"a -b(\"x y\")"});
    CHECK(sink.assignment_texts() == Texts{"x=1"});
}

TEST_CASE("an event out of its place in an answer set is refused") {
    const Events misplaced = GENERATE(values<Events>({
        cost("1"),
        Events{event::AssignmentsFollow{}},
        Events{event::Assignments{"x=1"}},
        Events{event::AnswerBegins{}, event::Entries{"a", space}, event::Assignments{"x=1"}},
        Events{event::AnswerBegins{}, event::Satisfiable{}},
        Events{event::AnswerBegins{}, event::AnswerBegins{}},
        Events{event::AnswerBegins{}, event::Entries{"a", space}, event::AssignmentsFollow{},
               event::Entries{"b", space}},
    }));
    CAPTURE(misplaced);
    CHECK(run(Selection::optimal, {misplaced}).outcome ==
          refused(LineRefusalKind::unrecognised_line));
}

TEST_CASE("a sink's failure stops the assembly") {
    ClosedSink sink;
    Assembler completing{Selection::optimal, sink};
    consume_accepted(completing, answer("a"));
    CHECK(completing.consume(event::Satisfiable{}) ==
          std::unexpected<AssemblyFailure>{IoFailure{IoFailure::Act::write_output, EBADF}});
    Assembler finishing{Selection::optimal, sink};
    consume_accepted(finishing, answer("a", "2"));
    consume_accepted(finishing, ev(event::Satisfiable{}));
    CHECK(finishing.finish() ==
          std::unexpected<AssemblyFailure>{IoFailure{IoFailure::Act::write_output, EBADF}});
}
