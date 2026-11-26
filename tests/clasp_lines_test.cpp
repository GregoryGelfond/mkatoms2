// clingo's lines, as clasp/src/clasp_output.cpp of potassco/clingo v5.8.2 prints them.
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

#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace event = mkatoms::event;
using mkatoms::ClaspLines;
using mkatoms::Cost;
using mkatoms::Event;
using mkatoms::LineRefusalKind;
using enum mkatoms::Separator;

// Returns a classifier of clasp's lines that has read clingo's preamble.
ClaspLines after_preamble() {
    ClaspLines classifier;
    REQUIRE(classify_lines(classifier,
                           {"clingo version 5.8.2", "Reading from program.lp", "Solving..."}) ==
            std::vector<Classification>{event::Preamble{}, event::Preamble{}, event::Preamble{}});
    return classifier;
}

// Returns a classifier of clasp's lines that has read a satisfiable run of clingo's up to its
// statistics.
ClaspLines after_conclusion() {
    ClaspLines classifier = after_preamble();
    REQUIRE(classify_lines(classifier, {"Answer: 1 (Time: 0.000s)", "a", "SATISFIABLE", ""}) ==
            std::vector<Classification>{event::AnswerBegins{}, event::Entries{"a", space},
                                        event::Satisfiable{}, event::Postamble{}});
    return classifier;
}

} // namespace

TEST_CASE("an answer header begins an answer set") {
    const std::string_view header = GENERATE("Answer: 1 (Time: 0.000s)", "Answer: 1");
    ClaspLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {header}) ==
          std::vector<Classification>{event::AnswerBegins{}});
}

TEST_CASE("the line after an answer header is its entry line even when empty") {
    const std::string_view line = GENERATE("", "SATISFIABLE", "Answer: 2 (Time: 0.000s)");
    ClaspLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {"Answer: 1 (Time: 0.000s)", line}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{line, space}});
}

TEST_CASE("an optimization line reports its cost") {
    ClaspLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {"Answer: 1 (Time: 0.000s)", "in(2)", "Optimization: 1 0"}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{"in(2)", space},
                                      event::CostReported{Cost::positional("1 0").value()}});
}

TEST_CASE("a restarted answer number settles the answer sets that follow") {
    ClaspLines classifier = after_preamble();
    CHECK(classify_lines(classifier,
                         {"Answer: 1 (Time: 0.000s)", "in(3)", "Answer: 2 (Time: 0.000s)", "in(1)",
                          "Answer: 1 (Time: 0.000s)", "in(1)", "Answer: 2 (Time: 0.000s)"}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{"in(3)", space},
                                      event::AnswerBegins{}, event::Entries{"in(1)", space},
                                      event::SettledAnswersFollow{}, event::Entries{"in(1)", space},
                                      event::AnswerBegins{}});
    ClaspLines restarted_at_the_last_number = after_preamble();
    CHECK(classify_lines(restarted_at_the_last_number,
                         {"Answer: 1 (Time: 0.000s)", "in(2)", "Optimization: 1",
                          "Answer: 1 (Time: 0.000s)"}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{"in(2)", space},
                                      event::CostReported{Cost::positional("1").value()},
                                      event::SettledAnswersFollow{}});
}

TEST_CASE("each status word maps to its conclusion") {
    const auto [word, conclusion] = GENERATE(table<std::string_view, Event>({
        {"SATISFIABLE", event::Satisfiable{}},
        {"UNSATISFIABLE", event::Unsatisfiable{}},
        {"OPTIMUM FOUND", event::OptimumProven{}},
        {"UNKNOWN", event::Unknown{}},
    }));
    CAPTURE(word);
    ClaspLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {word, ""}) ==
          std::vector<Classification>{conclusion, event::Postamble{}});
}

TEST_CASE("a model count with a plus stopped at its limit") {
    ClaspLines classifier = after_conclusion();
    CHECK(classify_lines(classifier, {"Models       : 1+"}) ==
          std::vector<Classification>{event::SearchStoppedAtLimit{}});
}

TEST_CASE("a model count without a plus exhausted the search") {
    ClaspLines classifier = after_conclusion();
    CHECK(classify_lines(classifier, {"Models       : 2"}) ==
          std::vector<Classification>{event::SearchExhausted{}});
}

TEST_CASE("an interruption statistic cuts the search short") {
    ClaspLines classifier = after_conclusion();
    CHECK(classify_lines(classifier, {"INTERRUPTED  : 1"}) ==
          std::vector<Classification>{event::SearchCutShort{}});
}

TEST_CASE("a time-limit statistic cuts the search short") {
    ClaspLines classifier = after_conclusion();
    CHECK(classify_lines(classifier, {"TIME LIMIT   : 1"}) ==
          std::vector<Classification>{event::SearchCutShort{}});
}

TEST_CASE("optimum and optimization statistics report optimisation") {
    ClaspLines classifier = after_conclusion();
    CHECK(classify_lines(classifier,
                         {"  Optimum    : yes", "  Optimal    : 2", "Optimization : 1 0"}) ==
          std::vector<Classification>{event::OptimisationReported{}, event::OptimisationReported{},
                                      event::OptimisationReported{}});
}

// clasp_output.cpp prints Optimum for any run with costs, but Optimal and Optimization only if
// run.optimize() (lines 818-823), which is e->optimize() || e->lastModel().opt (clasp_facade.cpp
// lines 1082-1087): it holds in opt and optN modes, and neither part holds in enumerate mode
// (enumerator.h line 224, enumerator.cpp line 281).
TEST_CASE("a summary line after Optimum that states no optimisation shows costs not optimised") {
    ClaspLines classifier = after_preamble();
    CHECK(classify_lines(classifier,
                         {"Answer: 3 (Time: 0.000s)", "in(1)", "Optimization: 5", "OPTIMUM FOUND",
                          "", "Models       : 3", "  Optimum    : yes", "Calls        : 1"}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{"in(1)", space},
                                      event::CostReported{Cost::positional("5").value()},
                                      event::OptimumProven{}, event::Postamble{},
                                      event::SearchExhausted{}, event::OptimisationReported{},
                                      event::CostsNotOptimised{}});
}

TEST_CASE("a summary line after Optimum that states optimisation shows costs optimised") {
    ClaspLines opt = after_conclusion();
    CHECK(classify_lines(opt, {"Models       : 2", "  Optimum    : yes", "Optimization : 1",
                               "Calls        : 1"}) ==
          std::vector<Classification>{event::SearchExhausted{}, event::OptimisationReported{},
                                      event::OptimisationReported{}, event::Postamble{}});
    ClaspLines optn = after_conclusion();
    CHECK(classify_lines(optn, {"Models       : 4", "  Optimum    : yes", "  Optimal    : 2",
                                "Optimization : 1 0", "Calls        : 1"}) ==
          std::vector<Classification>{event::SearchExhausted{}, event::OptimisationReported{},
                                      event::OptimisationReported{}, event::OptimisationReported{},
                                      event::Postamble{}});
    ClaspLines unproven = after_conclusion();
    CHECK(classify_lines(unproven, {"Models       : 1+", "  Optimum    : unknown",
                                    "Optimization : 2", "Calls        : 1"}) ==
          std::vector<Classification>{event::SearchStoppedAtLimit{}, event::OptimisationReported{},
                                      event::OptimisationReported{}, event::Postamble{}});
}

TEST_CASE("a second Solving... is refused as unsupported") {
    ClaspLines after_answer = after_preamble();
    CHECK(classify_lines(after_answer, {"Answer: 1 (Time: 0.021s)", "", "Solving..."}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{"", space},
                                      std::unexpected(LineRefusalKind::unsupported_mode)});
    ClaspLines before_answers = after_preamble();
    CHECK(classify_lines(before_answers, {"Solving..."}) ==
          std::vector<Classification>{std::unexpected(LineRefusalKind::unsupported_mode)});
}

TEST_CASE("a consequences line is refused as unsupported") {
    ClaspLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {"Answer: 1 (Time: 0.000s)", "a", "Consequences: [6;7]"}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{"a", space},
                                      std::unexpected(LineRefusalKind::unsupported_mode)});
}

TEST_CASE("a consequence statistic is refused as unsupported") {
    const std::string_view statistic =
        GENERATE("  Brave      : yes", "  Cautious   : yes", "Consequences : 7");
    ClaspLines classifier = after_conclusion();
    CHECK(classify_lines(classifier, {"Models       : 2", statistic}) ==
          std::vector<Classification>{event::SearchExhausted{},
                                      std::unexpected(LineRefusalKind::unsupported_mode)});
}

TEST_CASE("a statistics section title begins the detailed statistics") {
    ClaspLines classifier = after_conclusion();
    CHECK(classify_lines(classifier, {"Models       : 2", "Clingcon", "Models       : 0"}) ==
          std::vector<Classification>{event::SearchExhausted{}, event::Postamble{},
                                      event::Postamble{}});
}

TEST_CASE("a models line in the detailed statistics is skipped") {
    ClaspLines classifier = after_conclusion();
    CHECK(classify_lines(classifier,
                         {"Models       : 1+", "", "============ Thread Stats ============", "",
                          "[Thread 0]", "", "Models       : 0"}) ==
          std::vector<Classification>{event::SearchStoppedAtLimit{}, event::Postamble{},
                                      event::Postamble{}, event::Postamble{}, event::Postamble{},
                                      event::Postamble{}, event::Postamble{}});
}

TEST_CASE("a protocol line after the conclusion is refused") {
    const std::string_view line =
        GENERATE("Reading from program.lp", "Solving...", "Answer: 1 (Time: 0.000s)",
                 "Update: 1 (Time: 0.000s)", "SATISFIABLE");
    ClaspLines classifier = after_conclusion();
    CHECK(classify_lines(classifier, {line}) ==
          std::vector<Classification>{std::unexpected(LineRefusalKind::unsupported_mode)});
}

TEST_CASE("a protocol line in the detailed statistics is refused") {
    const std::string_view line =
        GENERATE("Reading from program.lp", "Solving...", "Answer: 1 (Time: 0.000s)",
                 "Update: 1 (Time: 0.000s)", "SATISFIABLE");
    CAPTURE(line);
    ClaspLines classifier = after_conclusion();
    CHECK(classify_lines(classifier, {"Clingcon", line}) ==
          std::vector<Classification>{event::Postamble{},
                                      std::unexpected(LineRefusalKind::unsupported_mode)});
}

TEST_CASE("an unrecognised line after an answer set's cost line is refused") {
    ClaspLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {"Answer: 1 (Time: 0.000s)", "a", "Optimization: 1", "b"}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{"a", space},
                                      event::CostReported{Cost::positional("1").value()},
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
}

TEST_CASE("a numbered line without the answer prefix is refused") {
    ClaspLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {"Answers 1"}) ==
          std::vector<Classification>{std::unexpected(LineRefusalKind::unrecognised_line)});
}

TEST_CASE("an unrecognised protocol line is refused") {
    const std::string_view line = GENERATE("b", "", "Answer: one", "Answer: 2 x",
                                           "Answer: 2 (Time: 0.000s", "Optimization : 1");
    ClaspLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {"Answer: 1 (Time: 0.000s)", "a", line}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{"a", space},
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
}

TEST_CASE("a progression line is ignorable") {
    ClaspLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {"Progression : [     1;inf] (Time: 0.000s)",
                                      "Answer: 1 (Time: 0.000s)", "in(3)", "Optimization: 1 1",
                                      "Progression : [1;1] (Error: 0 Time: 0.000s)"}) ==
          std::vector<Classification>{
              event::Ignorable{}, event::AnswerBegins{}, event::Entries{"in(3)", space},
              event::CostReported{Cost::positional("1 1").value()}, event::Ignorable{}});
}

TEST_CASE("an update header is refused as unsupported") {
    ClaspLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {"Update: 1 (Time: 0.000s)"}) ==
          std::vector<Classification>{std::unexpected(LineRefusalKind::unsupported_mode)});
}

TEST_CASE("a line without a key begins the detailed statistics") {
    ClaspLines classifier = after_conclusion();
    CHECK(classify_lines(classifier, {"             : 7", "Models       : 0"}) ==
          std::vector<Classification>{event::Postamble{}, event::Postamble{}});
}

TEST_CASE("a model count that is not a number is refused") {
    const std::string_view count =
        GENERATE("Models       : ", "Models       : x", "Models       : 1++", "Models       : +",
                 "Models       : 12x");
    ClaspLines classifier = after_conclusion();
    CHECK(classify_lines(classifier, {count}) ==
          std::vector<Classification>{std::unexpected(LineRefusalKind::unrecognised_line)});
}

TEST_CASE("other statistics are postamble") {
    ClaspLines classifier = after_conclusion();
    CHECK(classify_lines(classifier,
                         {"Models       : 2", "Calls        : 1",
                          "Time         : 0.000s (Solving: 0.00s 1st Model: 0.00s Unsat: 0.00s)",
                          "CPU Time     : 0.000s", "Threads      : 2        (Winner: 1)"}) ==
          std::vector<Classification>{event::SearchExhausted{}, event::Postamble{},
                                      event::Postamble{}, event::Postamble{}, event::Postamble{}});
}

TEST_CASE("a malformed optimization line is refused") {
    ClaspLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {"Answer: 1 (Time: 0.000s)", "in(2)", "Optimization: 1 x"}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{"in(2)", space},
                                      std::unexpected(LineRefusalKind::malformed_cost)});
}

TEST_CASE("an optimization line follows only an entry line") {
    ClaspLines before_answers = after_preamble();
    CHECK(classify_lines(before_answers, {"Optimization: 1"}) ==
          std::vector<Classification>{std::unexpected(LineRefusalKind::unrecognised_line)});
    ClaspLines after_cost = after_preamble();
    CHECK(classify_lines(after_cost, {"Answer: 1 (Time: 0.000s)", "in(2)", "Optimization: 2",
                                      "Optimization: 1"}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{"in(2)", space},
                                      event::CostReported{Cost::positional("2").value()},
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
    ClaspLines after_progression = after_preamble();
    CHECK(classify_lines(after_progression,
                         {"Answer: 1 (Time: 0.000s)", "in(2)", "Optimization: 2",
                          "Progression : [1;2] (Error: 1 Time: 0.000s)", "Optimization: 1"}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{"in(2)", space},
                                      event::CostReported{Cost::positional("2").value()},
                                      event::Ignorable{},
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
}

// clasp_output.cpp prints a run's last answer set again with the lines a quiet level withheld
// from it (lines 160-165).
TEST_CASE("a cost line after an answer set printed without one is refused as unsupported") {
    ClaspLines repeated = after_preamble();
    CHECK(classify_lines(repeated,
                         {"Answer: 1 (Time: 0.000s)", "in(2)", "Answer: 2 (Time: 0.000s)", "in(1)",
                          "Answer: 2 (Time: 0.000s)", "in(1)", "Optimization: 1"}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{"in(2)", space},
                                      event::AnswerBegins{}, event::Entries{"in(1)", space},
                                      event::SettledAnswersFollow{}, event::Entries{"in(1)", space},
                                      std::unexpected(LineRefusalKind::unsupported_mode)});
    ClaspLines after_progression = after_preamble();
    CHECK(classify_lines(after_progression,
                         {"Answer: 1 (Time: 0.000s)", "in(2)",
                          "Progression : [1;2] (Error: 1 Time: 0.000s)", "Optimization: 1"}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{"in(2)", space},
                                      event::Ignorable{},
                                      std::unexpected(LineRefusalKind::unsupported_mode)});
}

// clasp_output.cpp prints an answer set's entry line and its cost line each only at the quiet
// levels that allow it (lines 1010-1011 and 1016-1017).
TEST_CASE("a cost line in place of an entry line is refused as unsupported") {
    ClaspLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {"Answer: 1 (Time: 0.000s)", "Optimization: 2"}) ==
          std::vector<Classification>{event::AnswerBegins{},
                                      std::unexpected(LineRefusalKind::unsupported_mode)});
}

TEST_CASE("a run that prints a cost line with every answer set is read through its restart") {
    const std::vector<std::string> transcript = transcript_lines("clingo/optn");
    ClaspLines classifier;
    CHECK(classify_lines(classifier, transcript) ==
          std::vector<Classification>{event::Preamble{},
                                      event::Preamble{},
                                      event::Preamble{},
                                      event::AnswerBegins{},
                                      event::Entries{"in(3)", space},
                                      event::CostReported{Cost::positional("1 1").value()},
                                      event::AnswerBegins{},
                                      event::Entries{"in(1)", space},
                                      event::CostReported{Cost::positional("1 0").value()},
                                      event::SettledAnswersFollow{},
                                      event::Entries{"in(1)", space},
                                      event::CostReported{Cost::positional("1 0").value()},
                                      event::AnswerBegins{},
                                      event::Entries{"in(2)", space},
                                      event::CostReported{Cost::positional("1 0").value()},
                                      event::OptimumProven{},
                                      event::Postamble{},
                                      event::SearchExhausted{},
                                      event::OptimisationReported{},
                                      event::OptimisationReported{},
                                      event::OptimisationReported{},
                                      event::Postamble{},
                                      event::Postamble{},
                                      event::Postamble{}});
}

TEST_CASE("a protocol line ends the preamble wherever it stands") {
    ClaspLines classifier;
    CHECK(classify_lines(classifier,
                         {"clingo version 5.8.2", "Progression : [     1;inf] (Time: 0.000s)",
                          "Reading      : 0.000s"}) ==
          std::vector<Classification>{event::Preamble{}, event::Ignorable{},
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
}

TEST_CASE("a protocol line in the preamble is classified as the protocol classifies it") {
    const auto [line, classified] = GENERATE(table<std::string_view, Classification>({
        {"Answer: 1 (Time: 0.000s)", event::AnswerBegins{}},
        {"Answer: 1 (Time: 0.000s", std::unexpected(LineRefusalKind::unrecognised_line)},
        {"Progression : [1;2] (Error: 1 Time: 0.000s)", event::Ignorable{}},
        {"SATISFIABLE", event::Satisfiable{}},
        {"Update: 1 (Time: 0.000s)", std::unexpected(LineRefusalKind::unsupported_mode)},
        {"Consequences: [1;2]", std::unexpected(LineRefusalKind::unsupported_mode)},
        {"Optimization: 1", std::unexpected(LineRefusalKind::unrecognised_line)},
    }));
    CAPTURE(line);
    ClaspLines classifier;
    CHECK(classify_lines(classifier, {"clingo version 5.8.2", "Reading from program.lp", line}) ==
          std::vector<Classification>{event::Preamble{}, event::Preamble{}, classified});
}

TEST_CASE("an orphan optimization line before any answer set is refused") {
    ClaspLines without_bound;
    CHECK(classify_lines(without_bound,
                         {"clingo version 5.8.2", "Reading from program.lp", "Optimization: 1"}) ==
          std::vector<Classification>{event::Preamble{}, event::Preamble{},
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
    ClaspLines after_bound;
    CHECK(classify_lines(after_bound,
                         {"clingo version 5.8.2", "Progression : [     1;inf] (Time: 0.000s)",
                          "Optimization: 1"}) ==
          std::vector<Classification>{event::Preamble{}, event::Ignorable{},
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
}

TEST_CASE("an unlisted preamble line is skipped") {
    ClaspLines classifier;
    CHECK(classify_lines(classifier, {"clingo version 5.8.2", "Reading from program.lp",
                                      "Reading      : 0.000s", "Preprocessing: 0.000s",
                                      "Solving...", "Answer: 1 (Time: 0.000s)"}) ==
          std::vector<Classification>{event::Preamble{}, event::Preamble{}, event::Preamble{},
                                      event::Preamble{}, event::Preamble{}, event::AnswerBegins{}});
}

TEST_CASE("a transcript without a preamble may begin with an answer header") {
    ClaspLines classifier;
    CHECK(classify_lines(classifier, {"Answer: 1 (Time: 0.000s)", "a", "SATISFIABLE"}) ==
          std::vector<Classification>{event::AnswerBegins{}, event::Entries{"a", space},
                                      event::Satisfiable{}});
}

TEST_CASE("a conclusion may end the preamble before any solving") {
    ClaspLines classifier;
    CHECK(classify_lines(classifier, {"clingo version 5.8.2", "Reading from program.lp", "UNKNOWN",
                                      "", "Models       : 0+"}) ==
          std::vector<Classification>{event::Preamble{}, event::Preamble{}, event::Unknown{},
                                      event::Postamble{}, event::Postamble{}});
}

TEST_CASE("a plus after a time limit adds nothing") {
    ClaspLines classifier = after_conclusion();
    CHECK(classify_lines(classifier, {"TIME LIMIT   : 1", "Models       : 3+"}) ==
          std::vector<Classification>{event::SearchCutShort{}, event::Postamble{}});
}

TEST_CASE("a plus after an interruption adds nothing") {
    ClaspLines classifier = after_conclusion();
    CHECK(classify_lines(classifier, {"INTERRUPTED  : 1", "Models       : 3+"}) ==
          std::vector<Classification>{event::SearchCutShort{}, event::Postamble{}});
}

TEST_CASE("a plus after UNKNOWN adds nothing") {
    ClaspLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {"UNKNOWN", "", "Models       : 0+"}) ==
          std::vector<Classification>{event::Unknown{}, event::Postamble{}, event::Postamble{}});
}
