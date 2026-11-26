// clingcon's lines, as app/main.cc of potassco/clingcon v5.2.1 prints them over clasp's.
#include "classify/clingcon_lines.hpp"

#include "classify/clasp_lines.hpp"
#include "classifying.hpp"
#include "mkatoms/cost.hpp"
#include "mkatoms/entry.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"
#include "printing.hpp" // IWYU pragma: keep

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace event = mkatoms::event;
using mkatoms::ClaspLines;
using mkatoms::ClingconLines;
using mkatoms::Cost;
using mkatoms::Event;
using mkatoms::LineRefusalKind;
using enum mkatoms::Separator;

// Returns a clingcon classifier that has read clingcon's preamble.
ClingconLines after_preamble() {
    ClingconLines classifier;
    REQUIRE(classify_lines(classifier,
                           {"clingcon version 5.2.1", "Reading from program.lp", "Solving..."}) ==
            std::vector<Classification>{event::Preamble{}, event::Preamble{}, event::Preamble{}});
    return classifier;
}

} // namespace

TEST_CASE("the line after a clingcon answer header is its entry line whatever it is") {
    const std::string_view line = GENERATE("Cost: 1", "Assignment:");
    CAPTURE(line);
    ClingconLines first = after_preamble();
    CHECK(classify_lines(first, {"Answer: 1 (Time: 0.000s)", line}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{line, space}});
    ClingconLines restarted = after_preamble();
    CHECK(classify_lines(restarted,
                         {"Answer: 1 (Time: 0.000s)", "a", "Answer: 1 (Time: 0.000s)", line}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{"a", space},
                                      event::SettledAnswersFollow{}, event::Entries{line, space}});
}

TEST_CASE("an assignment block follows the entry line") {
    ClingconLines classifier = after_preamble();
    CHECK(classify_lines(classifier,
                         {"Answer: 1 (Time: 0.000s)", "", "Assignment:", "x=1 y=3", "Cost: 2"}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{"", space},
                                      event::AssignmentsFollow{}, event::Assignments{"x=1 y=3"},
                                      event::CostReported{Cost::positional("2").value()}});
}

TEST_CASE("the line after Assignment: is the assignment line even when empty") {
    const std::string_view line = GENERATE("", "SATISFIABLE");
    ClingconLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {"Answer: 1 (Time: 0.000s)", "a", "Assignment:", line}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{"a", space},
                                      event::AssignmentsFollow{}, event::Assignments{line}});
}

TEST_CASE("clingo lines are classified as clingo classifies them") {
    const std::vector<std::string> clingo_transcript = transcript_lines("clingo/enumeration");
    REQUIRE_FALSE(clingo_transcript.empty());
    std::vector<std::string> clingcon_transcript = clingo_transcript;
    clingcon_transcript.front() = "clingcon version 5.2.1";
    ClaspLines clingo;
    const std::vector<Classification> by_clingo = classify_lines(clingo, clingo_transcript);
    REQUIRE(std::ranges::all_of(by_clingo,
                                [](const Classification &result) { return result.has_value(); }));
    ClingconLines clingcon;
    CHECK(classify_lines(clingcon, clingcon_transcript) == by_clingo);
}

TEST_CASE("a clingcon assignment or cost line in the preamble is refused") {
    const std::string_view line = GENERATE("Assignment:", "Assignment: x=1", "Cost: 2");
    CAPTURE(line);
    ClingconLines classifier;
    CHECK(classify_lines(classifier, {"clingcon version 5.2.1", "Reading from program.lp", line}) ==
          std::vector<Classification>{event::Preamble{}, event::Preamble{},
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
}

TEST_CASE("a clingcon cost line after the conclusion is a summary statistic") {
    ClingconLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {"Answer: 1 (Time: 0.000s)", "a", "Assignment:", "x=1",
                                      "SATISFIABLE", "", "Cost: 2"}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{"a", space},
                                      event::AssignmentsFollow{}, event::Assignments{"x=1"},
                                      event::Satisfiable{}, event::Postamble{},
                                      event::Postamble{}});
}

TEST_CASE("a clingcon cost line after any conclusion is a summary statistic") {
    const auto [conclusion, concluded] = GENERATE(table<std::string_view, Event>({
        {"SATISFIABLE", event::Satisfiable{}},
        {"UNSATISFIABLE", event::Unsatisfiable{}},
        {"OPTIMUM FOUND", event::OptimumProven{}},
        {"UNKNOWN", event::Unknown{}},
    }));
    CAPTURE(conclusion);
    ClingconLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {conclusion, "", "Cost: 2"}) ==
          std::vector<Classification>{concluded, event::Postamble{}, event::Postamble{}});
}

TEST_CASE("an assignment header follows only an entry line") {
    ClingconLines before_answers = after_preamble();
    CHECK(classify_lines(before_answers, {"Assignment:"}) ==
          std::vector<Classification>{std::unexpected(LineRefusalKind::unrecognised_line)});
    ClingconLines after_assignments = after_preamble();
    CHECK(classify_lines(after_assignments,
                         {"Answer: 1 (Time: 0.000s)", "a", "Assignment:", "x=1", "Assignment:"}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{"a", space},
                                      event::AssignmentsFollow{}, event::Assignments{"x=1"},
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
}

TEST_CASE("a cost line follows only an assignment line") {
    ClingconLines after_entries = after_preamble();
    CHECK(classify_lines(after_entries, {"Answer: 1 (Time: 0.000s)", "a", "Cost: 2"}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{"a", space},
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
    ClingconLines after_cost = after_preamble();
    CHECK(classify_lines(after_cost, {"Answer: 1 (Time: 0.000s)", "a", "Assignment:", "x=1",
                                      "Cost: 2", "Cost: 1"}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{"a", space},
                                      event::AssignmentsFollow{}, event::Assignments{"x=1"},
                                      event::CostReported{Cost::positional("2").value()},
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
}

TEST_CASE("a malformed cost line is refused") {
    ClingconLines classifier = after_preamble();
    CHECK(classify_lines(classifier,
                         {"Answer: 1 (Time: 0.000s)", "a", "Assignment:", "x=1", "Cost: two"}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{"a", space},
                                      event::AssignmentsFollow{}, event::Assignments{"x=1"},
                                      std::unexpected(LineRefusalKind::malformed_cost)});
}

TEST_CASE("clasp's optimization line is read after the assignment block") {
    ClingconLines after_cost = after_preamble();
    CHECK(classify_lines(after_cost, {"Answer: 1 (Time: 0.000s)", "a", "Assignment:", "x=1",
                                      "Cost: 3", "Optimization: 2"}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{"a", space},
                                      event::AssignmentsFollow{}, event::Assignments{"x=1"},
                                      event::CostReported{Cost::positional("3").value()},
                                      event::CostReported{Cost::positional("2").value()}});
    ClingconLines after_assignments = after_preamble();
    CHECK(classify_lines(after_assignments, {"Answer: 1 (Time: 0.000s)", "a", "Assignment:", "x=1",
                                             "Optimization: 2"}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{"a", space},
                                      event::AssignmentsFollow{}, event::Assignments{"x=1"},
                                      event::CostReported{Cost::positional("2").value()}});
}

TEST_CASE("clasp's cost line after each assignment block reports each answer set's cost") {
    ClingconLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {"Answer: 1 (Time: 0.000s)", "in(2)", "Assignment:", "x=1",
                                      "Optimization: 2", "Answer: 2 (Time: 0.000s)", "in(1)",
                                      "Assignment:", "x=1", "Optimization: 1", "OPTIMUM FOUND"}) ==
          std::vector<Classification>{
              event::AnswerBegins{}, event::Entries{"in(2)", space}, event::AssignmentsFollow{},
              event::Assignments{"x=1"}, event::CostReported{Cost::positional("2").value()},
              event::AnswerBegins{}, event::Entries{"in(1)", space}, event::AssignmentsFollow{},
              event::Assignments{"x=1"}, event::CostReported{Cost::positional("1").value()},
              event::OptimumProven{}});
}

TEST_CASE("clasp's cost line after an answer set printed without one is refused as unsupported") {
    ClingconLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {"Answer: 1 (Time: 0.000s)", "in(2)", "Assignment:", "x=1",
                                      "Answer: 2 (Time: 0.001s)", "in(1)", "Assignment:", "x=1",
                                      "Answer: 2 (Time: 0.001s)", "in(1)", "Assignment:", "x=1",
                                      "Optimization: 1"}) ==
          std::vector<Classification>{
              event::AnswerBegins{}, event::Entries{"in(2)", space}, event::AssignmentsFollow{},
              event::Assignments{"x=1"}, event::AnswerBegins{}, event::Entries{"in(1)", space},
              event::AssignmentsFollow{}, event::Assignments{"x=1"}, event::SettledAnswersFollow{},
              event::Entries{"in(1)", space}, event::AssignmentsFollow{}, event::Assignments{"x=1"},
              std::unexpected(LineRefusalKind::unsupported_mode)});
}

TEST_CASE("the next answer header follows an assignment block") {
    ClingconLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {"Answer: 1 (Time: 0.000s)", "", "Assignment:", "x=1 y=3",
                                      "Answer: 2 (Time: 0.000s)", "a", "Assignment:", "x=1 y=3",
                                      "SATISFIABLE"}) ==
          std::vector<Classification>{
              event::AnswerBegins{}, event::Entries{"", space}, event::AssignmentsFollow{},
              event::Assignments{"x=1 y=3"}, event::AnswerBegins{}, event::Entries{"a", space},
              event::AssignmentsFollow{}, event::Assignments{"x=1 y=3"}, event::Satisfiable{}});
}
