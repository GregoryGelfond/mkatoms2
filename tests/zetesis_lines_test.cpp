// zetesis's lines, as crates/zetesis-cli/src/view/human.rs of zetesis v0.8.0 prints them.
#include "classify/zetesis_lines.hpp"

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
#include <string_view>
#include <vector>

namespace {

namespace event = mkatoms::event;
using mkatoms::Cost;
using mkatoms::Event;
using mkatoms::LineRefusalKind;
using mkatoms::ZetesisLines;
using enum mkatoms::Separator;

// Returns a zetesis classifier that has read zetesis's preamble.
ZetesisLines after_preamble() {
    ZetesisLines classifier;
    REQUIRE(classify_lines(classifier,
                           {"zetesis 0.8.0 | Copyright (c) 2026 Gregory Gelfond | MIT License",
                            "Backend: CPU · 14 threads · eager grounding", ""}) ==
            std::vector<Classification>{event::Preamble{}, event::Preamble{}, event::Preamble{}});
    return classifier;
}

// Returns a zetesis classifier that has read an answer set and an incomplete status word.
ZetesisLines after_incomplete() {
    ZetesisLines classifier = after_preamble();
    REQUIRE(
        classify_lines(classifier, {"Answer: 1", "a", "INCOMPLETE: operation deadline expired"}) ==
        std::vector<Classification>{event::SettledAnswersFollow{}, event::Entries{"a", space},
                                    event::Unknown{}});
    return classifier;
}

// Returns a zetesis classifier that has read a satisfiable run up to its statistics.
ZetesisLines after_satisfiable() {
    ZetesisLines classifier = after_preamble();
    REQUIRE(classify_lines(classifier, {"Answer: 1", "a", "SATISFIABLE"}) ==
            std::vector<Classification>{event::SettledAnswersFollow{}, event::Entries{"a", space},
                                        event::Satisfiable{}});
    return classifier;
}

} // namespace

TEST_CASE("a later zetesis answer header begins an answer set") {
    ZetesisLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {"Answer: 1", "in(1)", "Optimization: 1 0", "Answer: 2"}) ==
          std::vector<Classification>{event::SettledAnswersFollow{}, event::Entries{"in(1)", space},
                                      event::CostReported{Cost::positional("1 0").value()},
                                      event::AnswerBegins{}});
}

TEST_CASE("an answer limit stops the search at its limit") {
    ZetesisLines classifier = after_satisfiable();
    CHECK(classify_lines(classifier, {"Models: 1 (answer limit reached)"}) ==
          std::vector<Classification>{event::SearchStoppedAtLimit{}});
}

TEST_CASE("an incomplete search is cut short") {
    ZetesisLines classifier = after_incomplete();
    CHECK(classify_lines(classifier, {"Models: 67993 (search incomplete)"}) ==
          std::vector<Classification>{event::SearchCutShort{}});
}

TEST_CASE("INCOMPLETE is an unknown conclusion") {
    ZetesisLines classifier = after_preamble();
    CHECK(classify_lines(classifier,
                         {"Answer: 1", "a", "INCOMPLETE: SAT operation deadline expired", ""}) ==
          std::vector<Classification>{event::SettledAnswersFollow{}, event::Entries{"a", space},
                                      event::Unknown{}, event::Postamble{}});
}

TEST_CASE("a proved optimum with an incomplete family proves the optimum") {
    ZetesisLines classifier = after_incomplete();
    CHECK(classify_lines(classifier, {"Optimum proved; optimal family incomplete",
                                      "Models: 1 (search incomplete)"}) ==
          std::vector<Classification>{event::OptimumProven{}, event::SearchCutShort{}});
}

TEST_CASE("every zetesis answer set is settled") {
    ZetesisLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {"Answer: 1"}) ==
          std::vector<Classification>{event::SettledAnswersFollow{}});
}

TEST_CASE("a publication statistic is postamble") {
    ZetesisLines classifier = after_incomplete();
    CHECK(classify_lines(classifier, {"Publication: incomplete; complete model records: 1"}) ==
          std::vector<Classification>{event::Postamble{}});
}

TEST_CASE("a zetesis model count without a qualification exhausted the search") {
    ZetesisLines classifier = after_satisfiable();
    CHECK(classify_lines(classifier, {"Models: 2"}) ==
          std::vector<Classification>{event::SearchExhausted{}});
}

TEST_CASE("the line after a zetesis answer header is its entry line even when empty") {
    const std::string_view line = GENERATE("", "SATISFIABLE", "Answer: 2");
    ZetesisLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {"Answer: 1", line}) ==
          std::vector<Classification>{event::SettledAnswersFollow{}, event::Entries{line, space}});
}

TEST_CASE("a zetesis cost or malformed header before any answer set is refused") {
    const std::string_view line = GENERATE("Optimization: 1", "Answer: one");
    CAPTURE(line);
    ZetesisLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {line}) ==
          std::vector<Classification>{std::unexpected(LineRefusalKind::unrecognised_line)});
}

TEST_CASE("an unlisted zetesis preamble line is skipped") {
    const std::string_view line = GENERATE("Solving...", "Models: 1");
    ZetesisLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {line, "Answer: 1"}) ==
          std::vector<Classification>{event::Preamble{}, event::SettledAnswersFollow{}});
}

TEST_CASE("a zetesis optimization line follows only an entry line") {
    ZetesisLines after_cost = after_preamble();
    CHECK(
        classify_lines(after_cost, {"Answer: 1", "in(1)", "Optimization: 1", "Optimization: 1"}) ==
        std::vector<Classification>{event::SettledAnswersFollow{}, event::Entries{"in(1)", space},
                                    event::CostReported{Cost::positional("1").value()},
                                    std::unexpected(LineRefusalKind::unrecognised_line)});
}

TEST_CASE("each zetesis status word maps to its conclusion") {
    const auto [word, conclusion] = GENERATE(table<std::string_view, Event>({
        {"SATISFIABLE", event::Satisfiable{}},
        {"UNSATISFIABLE", event::Unsatisfiable{}},
        {"OPTIMUM FOUND", event::OptimumProven{}},
    }));
    CAPTURE(word);
    ZetesisLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {word, "Models: 0"}) ==
          std::vector<Classification>{conclusion, event::SearchExhausted{}});
}

TEST_CASE("zetesis's time and coverage lines are postamble") {
    ZetesisLines classifier = after_incomplete();
    CHECK(classify_lines(classifier, {"Publication: incomplete; complete model records: 1",
                                      "Search coverage: Some(Exhausted)", "",
                                      "Time: grounding 0.266 ms · solving 0.132 ms"}) ==
          std::vector<Classification>{event::Postamble{}, event::Postamble{}, event::Postamble{},
                                      event::Postamble{}});
}

TEST_CASE("a proved optimum after a stopped delivery proves the optimum") {
    ZetesisLines classifier = after_incomplete();
    CHECK(classify_lines(classifier, {"Publication: incomplete; complete model records: 1",
                                      "Search coverage: Some(Exhausted)",
                                      "Optimum proved; delivery incomplete"}) ==
          std::vector<Classification>{event::Postamble{}, event::Postamble{},
                                      event::OptimumProven{}});
}

TEST_CASE("a proved optimum anywhere else is refused") {
    ZetesisLines after_satisfiable_word = after_satisfiable();
    CHECK(classify_lines(after_satisfiable_word, {"Optimum proved; optimal family incomplete"}) ==
          std::vector<Classification>{std::unexpected(LineRefusalKind::unrecognised_line)});
    ZetesisLines after_model_count = after_incomplete();
    CHECK(classify_lines(after_model_count, {"Models: 1 (search incomplete)",
                                             "Optimum proved; optimal family incomplete"}) ==
          std::vector<Classification>{event::SearchCutShort{},
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
    ZetesisLines after_publication = after_incomplete();
    CHECK(classify_lines(after_publication, {"Publication: incomplete; complete model records: 1",
                                             "Optimum proved; delivery incomplete"}) ==
          std::vector<Classification>{event::Postamble{},
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
}

TEST_CASE("a zetesis model count of another form is refused") {
    const std::string_view count = GENERATE("Models: incomplete; complete model records: 1",
                                            "Models: 2 (more)", "Models: ", "Models: 2+");
    ZetesisLines classifier = after_satisfiable();
    CHECK(classify_lines(classifier, {count}) ==
          std::vector<Classification>{std::unexpected(LineRefusalKind::unrecognised_line)});
}

TEST_CASE("a zetesis protocol line after the conclusion is refused") {
    const std::string_view line =
        GENERATE("Backend: CPU · 14 threads · eager grounding", "Answer: 2", "SATISFIABLE",
                 "INCOMPLETE: operation cancelled");
    ZetesisLines classifier = after_satisfiable();
    CHECK(classify_lines(classifier, {line}) ==
          std::vector<Classification>{std::unexpected(LineRefusalKind::unsupported_mode)});
}

TEST_CASE("an unrecognised zetesis postamble line is refused") {
    const std::string_view line = GENERATE("Calls: 1", "Optimization: 1", "Models       : 2");
    ZetesisLines classifier = after_satisfiable();
    CHECK(classify_lines(classifier, {line}) ==
          std::vector<Classification>{std::unexpected(LineRefusalKind::unrecognised_line)});
}

TEST_CASE("an unrecognised zetesis line is refused") {
    const std::string_view line =
        GENERATE("Answer: 2 (Time: 0.000s)", "Progression : [1;2]", "", "UNKNOWN");
    ZetesisLines classifier = after_preamble();
    CHECK(classify_lines(classifier, {"Answer: 1", "a", line}) ==
          std::vector<Classification>{event::SettledAnswersFollow{}, event::Entries{"a", space},
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
}
