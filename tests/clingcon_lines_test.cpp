// clingcon's lines, as app/main.cc of potassco/clingcon v5.2.1 prints them over clasp's.
#include "classify/clasp_lines.hpp"

#include "classifying.hpp"
#include "cost.hpp"
#include "entry.hpp"
#include "event.hpp"
#include "printing.hpp" // IWYU pragma: keep
#include "refusal.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <expected>
#include <string_view>
#include <vector>

namespace {

namespace event = mkatoms::event;
using mkatoms::ClaspLines;
using mkatoms::Cost;
using mkatoms::Cue;
using mkatoms::Event;
using mkatoms::LineRefusalKind;
using enum mkatoms::Separator;

// Returns a classifier of clasp's lines that has read clingcon's preamble.
ClaspLines after_preamble() {
    ClaspLines classifier;
    REQUIRE(classify_lines(classifier,
                           {"clingcon version 5.2.1", "Reading from program.lp", "Solving..."}) ==
            std::vector<Classification>{Cue::skipped, Cue::skipped, Cue::skipped});
    return classifier;
}

} // namespace

TEST_CASE("the line after a clingcon answer header is its entry line whatever it is") {
    const std::string_view line = GENERATE("Cost: 1", "Assignment:");
    CAPTURE(line);
    ClaspLines first = after_preamble();
    CHECK(classify_lines(first, {"Answer: 1 (Time: 0.000s)", line}) ==
          std::vector<Classification>{Cue::answer_begins, event::Entries{line, space}});
    ClaspLines restarted = after_preamble();
    CHECK(classify_lines(restarted,
                         {"Answer: 1 (Time: 0.000s)", "a", "Answer: 1 (Time: 0.000s)", line}) ==
          std::vector<Classification>{Cue::answer_begins, event::Entries{"a", space},
                                      Cue::settled_answers_follow, event::Entries{line, space}});
}

TEST_CASE("an assignment block follows the entry line") {
    ClaspLines classifier = after_preamble();
    CHECK(classify_lines(classifier,
                         {"Answer: 1 (Time: 0.000s)", "", "Assignment:", "x=1 y=3", "Cost: 2"}) ==
          std::vector<Classification>{Cue::answer_begins, event::Entries{"", space},
                                      Cue::assignments_follow, event::Assignments{"x=1 y=3"},
                                      event::CostReported{Cost::positional("2").value()}});
}

TEST_CASE("the line after Assignment: is the assignment line even when empty") {
    const std::string_view line = GENERATE("", "SATISFIABLE");
    ClaspLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {"Answer: 1 (Time: 0.000s)", "a", "Assignment:", line}) ==
          std::vector<Classification>{Cue::answer_begins, event::Entries{"a", space},
                                      Cue::assignments_follow, event::Assignments{line}});
}

TEST_CASE("a clingcon assignment or cost line in the preamble is refused") {
    const std::string_view line = GENERATE("Assignment:", "Assignment: x=1", "Cost: 2");
    CAPTURE(line);
    ClaspLines classifier;
    CHECK(classify_lines(classifier, {"clingcon version 5.2.1", "Reading from program.lp", line}) ==
          std::vector<Classification>{Cue::skipped, Cue::skipped,
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
}

TEST_CASE("a clingcon cost line after the conclusion is a summary statistic") {
    ClaspLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {"Answer: 1 (Time: 0.000s)", "a", "Assignment:", "x=1",
                                      "SATISFIABLE", "", "Cost: 2"}) ==
          std::vector<Classification>{Cue::answer_begins, event::Entries{"a", space},
                                      Cue::assignments_follow, event::Assignments{"x=1"},
                                      Cue::satisfiable, Cue::skipped, Cue::skipped});
}

TEST_CASE("a clingcon cost line after any conclusion is a summary statistic") {
    const auto [conclusion, concluded] = GENERATE(table<std::string_view, Event>({
        {"SATISFIABLE", Cue::satisfiable},
        {"UNSATISFIABLE", Cue::unsatisfiable},
        {"OPTIMUM FOUND", Cue::optimum_proven},
        {"UNKNOWN", Cue::unknown},
    }));
    CAPTURE(conclusion);
    ClaspLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {conclusion, "", "Cost: 2"}) ==
          std::vector<Classification>{concluded, Cue::skipped, Cue::skipped});
}

TEST_CASE("an assignment header follows only an entry line") {
    ClaspLines before_answers = after_preamble();
    CHECK(classify_lines(before_answers, {"Assignment:"}) ==
          std::vector<Classification>{std::unexpected(LineRefusalKind::unrecognised_line)});
    ClaspLines after_assignments = after_preamble();
    CHECK(classify_lines(after_assignments,
                         {"Answer: 1 (Time: 0.000s)", "a", "Assignment:", "x=1", "Assignment:"}) ==
          std::vector<Classification>{Cue::answer_begins, event::Entries{"a", space},
                                      Cue::assignments_follow, event::Assignments{"x=1"},
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
    ClaspLines after_cost = after_preamble();
    CHECK(classify_lines(after_cost, {"Answer: 1 (Time: 0.000s)", "a", "Assignment:", "x=1",
                                      "Cost: 2", "Assignment:"}) ==
          std::vector<Classification>{Cue::answer_begins, event::Entries{"a", space},
                                      Cue::assignments_follow, event::Assignments{"x=1"},
                                      event::CostReported{Cost::positional("2").value()},
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
}

TEST_CASE("a cost line follows only an assignment line") {
    ClaspLines after_entries = after_preamble();
    CHECK(classify_lines(after_entries, {"Answer: 1 (Time: 0.000s)", "a", "Cost: 2"}) ==
          std::vector<Classification>{Cue::answer_begins, event::Entries{"a", space},
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
    ClaspLines after_cost = after_preamble();
    CHECK(classify_lines(after_cost, {"Answer: 1 (Time: 0.000s)", "a", "Assignment:", "x=1",
                                      "Cost: 2", "Cost: 1"}) ==
          std::vector<Classification>{Cue::answer_begins, event::Entries{"a", space},
                                      Cue::assignments_follow, event::Assignments{"x=1"},
                                      event::CostReported{Cost::positional("2").value()},
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
}

TEST_CASE("a malformed clingcon cost line is refused") {
    ClaspLines classifier = after_preamble();
    CHECK(classify_lines(classifier,
                         {"Answer: 1 (Time: 0.000s)", "a", "Assignment:", "x=1", "Cost: two"}) ==
          std::vector<Classification>{Cue::answer_begins, event::Entries{"a", space},
                                      Cue::assignments_follow, event::Assignments{"x=1"},
                                      std::unexpected(LineRefusalKind::malformed_cost)});
}

TEST_CASE("clasp's optimization line is read after the assignment block") {
    ClaspLines after_cost = after_preamble();
    CHECK(classify_lines(after_cost, {"Answer: 1 (Time: 0.000s)", "a", "Assignment:", "x=1",
                                      "Cost: 3", "Optimization: 2"}) ==
          std::vector<Classification>{Cue::answer_begins, event::Entries{"a", space},
                                      Cue::assignments_follow, event::Assignments{"x=1"},
                                      event::CostReported{Cost::positional("3").value()},
                                      event::CostReported{Cost::positional("2").value()}});
    ClaspLines after_assignments = after_preamble();
    CHECK(classify_lines(after_assignments, {"Answer: 1 (Time: 0.000s)", "a", "Assignment:", "x=1",
                                             "Optimization: 2"}) ==
          std::vector<Classification>{Cue::answer_begins, event::Entries{"a", space},
                                      Cue::assignments_follow, event::Assignments{"x=1"},
                                      event::CostReported{Cost::positional("2").value()}});
}

TEST_CASE("clasp's cost line after each assignment block reports each answer set's cost") {
    ClaspLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {"Answer: 1 (Time: 0.000s)", "in(2)", "Assignment:", "x=1",
                                      "Optimization: 2", "Answer: 2 (Time: 0.000s)", "in(1)",
                                      "Assignment:", "x=1", "Optimization: 1", "OPTIMUM FOUND"}) ==
          std::vector<Classification>{
              Cue::answer_begins, event::Entries{"in(2)", space}, Cue::assignments_follow,
              event::Assignments{"x=1"}, event::CostReported{Cost::positional("2").value()},
              Cue::answer_begins, event::Entries{"in(1)", space}, Cue::assignments_follow,
              event::Assignments{"x=1"}, event::CostReported{Cost::positional("1").value()},
              Cue::optimum_proven});
}

TEST_CASE("clasp's cost line after an answer set printed without one is refused as unsupported") {
    ClaspLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {"Answer: 1 (Time: 0.000s)", "in(2)", "Assignment:", "x=1",
                                      "Answer: 2 (Time: 0.001s)", "in(1)", "Assignment:", "x=1",
                                      "Answer: 2 (Time: 0.001s)", "in(1)", "Assignment:", "x=1",
                                      "Optimization: 1"}) ==
          std::vector<Classification>{
              Cue::answer_begins, event::Entries{"in(2)", space}, Cue::assignments_follow,
              event::Assignments{"x=1"}, Cue::answer_begins, event::Entries{"in(1)", space},
              Cue::assignments_follow, event::Assignments{"x=1"}, Cue::settled_answers_follow,
              event::Entries{"in(1)", space}, Cue::assignments_follow, event::Assignments{"x=1"},
              std::unexpected(LineRefusalKind::unsupported_mode)});
}

TEST_CASE("the next answer header follows an assignment block") {
    ClaspLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {"Answer: 1 (Time: 0.000s)", "", "Assignment:", "x=1 y=3",
                                      "Answer: 2 (Time: 0.000s)", "a", "Assignment:", "x=1 y=3",
                                      "SATISFIABLE"}) ==
          std::vector<Classification>{
              Cue::answer_begins, event::Entries{"", space}, Cue::assignments_follow,
              event::Assignments{"x=1 y=3"}, Cue::answer_begins, event::Entries{"a", space},
              Cue::assignments_follow, event::Assignments{"x=1 y=3"}, Cue::satisfiable});
}
