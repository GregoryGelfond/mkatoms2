// The DLV family's lines, as alviano/wasp@4332268 src/outputBuilders/ and DLV 2.1.2 print them.
#include "classify/brace_lines.hpp"

#include "classify/classifier.hpp"

#include "classifying.hpp"
#include "mkatoms/cost.hpp"
#include "mkatoms/entry.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"
#include "mkatoms/solver.hpp"
#include "printing.hpp" // IWYU pragma: keep

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace event = mkatoms::event;
using mkatoms::BraceLines;
using mkatoms::Classifier;
using mkatoms::Cost;
using mkatoms::Event;
using mkatoms::LineRefusalKind;
using mkatoms::Solver;
using enum mkatoms::Separator;

// Returns a classifier of brace lines that has read DLV 2's banner and the blank line after it.
BraceLines after_banner() {
    BraceLines classifier;
    REQUIRE(classify_lines(classifier, {"DLV 2.1.2", ""}) ==
            std::vector<Classification>{event::Preamble{}, event::Preamble{}});
    return classifier;
}

// Returns a classifier of brace lines that has read an optimisation run of DLV 2's up to its
// conclusion.
BraceLines after_optimum() {
    BraceLines classifier = after_banner();
    REQUIRE(classify_lines(classifier, {"{in(1)}", "COST 1@1", "OPTIMUM"}) ==
            std::vector<Classification>{event::Entries{"in(1)", comma_space},
                                        event::CostReported{Cost::levelled("1@1").value()},
                                        event::OptimumProven{}});
    return classifier;
}

} // namespace

TEST_CASE("a brace line is an entry line") {
    BraceLines classifier = after_banner();
    CHECK(classify_lines(classifier, {"{a, b}"}) ==
          std::vector<Classification>{event::Entries{"a, b", comma_space}});
}

TEST_CASE("an empty brace line has no entries") {
    BraceLines classifier = after_banner();
    CHECK(classify_lines(classifier, {"{}"}) ==
          std::vector<Classification>{event::Entries{"", comma_space}});
}

TEST_CASE("a COST line reports a levelled cost") {
    BraceLines classifier = after_banner();
    CHECK(classify_lines(classifier, {"{in(1)}", "COST 1@2 0@1"}) ==
          std::vector<Classification>{event::Entries{"in(1)", comma_space},
                                      event::CostReported{Cost::levelled("1@2 0@1").value()}});
}

TEST_CASE("OPTIMUM proves the optimum") {
    BraceLines classifier = after_banner();
    CHECK(classify_lines(classifier, {"{in(1)}", "COST 1@1", "{in(1)}", "OPTIMUM"}) ==
          std::vector<Classification>{event::Entries{"in(1)", comma_space},
                                      event::CostReported{Cost::levelled("1@1").value()},
                                      event::Entries{"in(1)", comma_space},
                                      event::OptimumProven{}});
}

TEST_CASE("INCOHERENT is unsatisfiable") {
    BraceLines classifier = after_banner();
    CHECK(classify_lines(classifier, {"INCOHERENT"}) ==
          std::vector<Classification>{event::Unsatisfiable{}});
    CHECK_FALSE(classifier.finish().has_value());
}

TEST_CASE("a transcript that listed answer sets ends satisfiable") {
    BraceLines classifier = after_banner();
    REQUIRE(classify_lines(classifier, {"{b, c}", "{a, c}"}) ==
            std::vector<Classification>{event::Entries{"b, c", comma_space},
                                        event::Entries{"a, c", comma_space}});
    CHECK(classifier.finish() == std::optional<Event>{event::Satisfiable{}});
}

TEST_CASE("a transcript with only a banner implies nothing") {
    const BraceLines classifier = after_banner();
    CHECK_FALSE(classifier.finish().has_value());
}

TEST_CASE("a WASP bound line is ignorable") {
    BraceLines classifier;
    CHECK(classify_lines(classifier,
                         {"WASP 2.0", "", "{in(2)}", "COST UB: 0", "COST 0@2 2@1", "COST LB: 0"}) ==
          std::vector<Classification>{event::Preamble{}, event::Preamble{},
                                      event::Entries{"in(2)", comma_space}, event::Ignorable{},
                                      event::CostReported{Cost::levelled("0@2 2@1").value()},
                                      event::Ignorable{}});
}

TEST_CASE("WASP lines are classified as DLV 2 classifies them") {
    const std::vector<std::string> wasp_transcript = transcript_lines("wasp/opt-restated");
    REQUIRE_FALSE(wasp_transcript.empty());
    std::vector<std::string> dlv_transcript = wasp_transcript;
    dlv_transcript.front() = "DLV 2.1.2";
    Classifier wasp{Solver::wasp};
    const std::vector<Classification> by_wasp = classify_lines(wasp, wasp_transcript);
    REQUIRE(std::ranges::all_of(by_wasp,
                                [](const Classification &result) { return result.has_value(); }));
    Classifier dlv{Solver::dlv};
    CHECK(classify_lines(dlv, dlv_transcript) == by_wasp);
}

TEST_CASE("a bound line ends the preamble") {
    const std::string_view line = GENERATE("", "WASP 2.0");
    BraceLines classifier;
    CHECK(classify_lines(classifier, {"WASP 2.0", "", "COST LB: 1", line}) ==
          std::vector<Classification>{event::Preamble{}, event::Preamble{}, event::Ignorable{},
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
}

TEST_CASE("a bound line may come before any answer set") {
    BraceLines classifier;
    CHECK(classify_lines(classifier, {"WASP 2.0", "", "COST LB: 1", "{in(1)}"}) ==
          std::vector<Classification>{event::Preamble{}, event::Preamble{}, event::Ignorable{},
                                      event::Entries{"in(1)", comma_space}});
}

TEST_CASE("an unlisted preamble line of the DLV family is skipped") {
    const std::string_view line = GENERATE("Answer: 1 (Time: 0.000s)", "Solving...");
    BraceLines classifier = after_banner();
    CHECK(classify_lines(classifier, {line, "{a}"}) ==
          std::vector<Classification>{event::Preamble{}, event::Entries{"a", comma_space}});
}

TEST_CASE("an orphan COST line before any answer set is refused") {
    BraceLines without_bound = after_banner();
    CHECK(classify_lines(without_bound, {"COST 1@1"}) ==
          std::vector<Classification>{std::unexpected(LineRefusalKind::unrecognised_line)});
    BraceLines after_bound;
    CHECK(classify_lines(after_bound, {"WASP 2.0", "", "COST LB: 1", "COST 1@1"}) ==
          std::vector<Classification>{event::Preamble{}, event::Preamble{}, event::Ignorable{},
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
}

TEST_CASE("a malformed brace line before any answer set is refused") {
    BraceLines classifier = after_banner();
    CHECK(classify_lines(classifier, {"{a, b", "{c}"}) ==
          std::vector<Classification>{std::unexpected(LineRefusalKind::unrecognised_line)});
}

TEST_CASE("OPTIMUM before any answer set is a conclusion") {
    BraceLines without_bound = after_banner();
    CHECK(classify_lines(without_bound, {"OPTIMUM", "{a}"}) ==
          std::vector<Classification>{event::OptimumProven{},
                                      std::unexpected(LineRefusalKind::unsupported_mode)});
    BraceLines after_bound;
    CHECK(classify_lines(after_bound, {"WASP 2.0", "", "COST LB: 1", "OPTIMUM"}) ==
          std::vector<Classification>{event::Preamble{}, event::Preamble{}, event::Ignorable{},
                                      event::OptimumProven{}});
    CHECK_FALSE(after_bound.finish().has_value());
}

TEST_CASE("a malformed COST line is refused") {
    BraceLines classifier = after_banner();
    CHECK(classify_lines(classifier, {"{in(1)}", "COST 1@x"}) ==
          std::vector<Classification>{event::Entries{"in(1)", comma_space},
                                      std::unexpected(LineRefusalKind::malformed_cost)});
}

TEST_CASE("a line of the DLV family after the conclusion is refused as unsupported") {
    const std::string_view line =
        GENERATE("{in(2)}", "COST 1@1", "COST UB: 1", "OPTIMUM", "INCOHERENT");
    BraceLines classifier = after_optimum();
    CHECK(classify_lines(classifier, {line}) ==
          std::vector<Classification>{std::unexpected(LineRefusalKind::unsupported_mode)});
}

TEST_CASE("any other line after the conclusion is refused as unrecognised") {
    const std::string_view line = GENERATE("", "Models: 1");
    BraceLines classifier = after_optimum();
    CHECK(classify_lines(classifier, {line}) ==
          std::vector<Classification>{std::unexpected(LineRefusalKind::unrecognised_line)});
}

TEST_CASE("an unrecognised line of the DLV family is refused") {
    const std::string_view line = GENERATE("", "a, b", "{a, b", "Answer: 1", "INCOHERENT");
    BraceLines classifier = after_banner();
    CHECK(classify_lines(classifier, {"{a}", line}) ==
          std::vector<Classification>{event::Entries{"a", comma_space},
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
}

TEST_CASE("another solver's banner as the first non-blank line is skipped") {
    BraceLines classifier;
    CHECK(classify_lines(classifier, {"WASP 2.0 [script: PYTHON]", "", "{a}"}) ==
          std::vector<Classification>{event::Preamble{}, event::Preamble{},
                                      event::Entries{"a", comma_space}});
}

TEST_CASE("a concluded transcript implies nothing more at its end") {
    const BraceLines classifier = after_optimum();
    CHECK_FALSE(classifier.finish().has_value());
}
