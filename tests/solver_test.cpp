#include "classify/solvers.hpp"

#include "classifying.hpp"
#include "entry.hpp"
#include "event.hpp"
#include "printing.hpp" // IWYU pragma: keep
#include "refusal.hpp"
#include "transcribing.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <expected>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace event = mkatoms::event;
using mkatoms::Classifier;
using mkatoms::Cue;
using mkatoms::Event;
using mkatoms::LineRefusalKind;
using mkatoms::Solver;
using enum mkatoms::Separator;

// Returns the cases recorded from a solver, such as clingo/enumeration.
std::vector<std::string> cases_recorded_from(Solver solver) {
    return recorded_cases() | std::views::filter([solver](const std::string &recorded_case) {
               return recorded_solver(recorded_case) == solver;
           }) |
           std::ranges::to<std::vector>();
}

// Returns the first non-blank line of a recorded case, if it has one.
std::optional<std::string> first_non_blank_line(std::string_view recorded_case) {
    const std::vector<std::string> lines = transcript_lines(recorded_case);
    const auto line =
        std::ranges::find_if(lines, [](const std::string &text) { return !text.empty(); });
    if (line == lines.end()) {
        return std::nullopt;
    }
    return *line;
}

} // namespace

TEST_CASE("each banner recognises its solver") {
    const auto [banner, solver] = GENERATE(table<std::string_view, Solver>({
        {"clingo version 5.8.2", Solver::clingo},
        {"clingcon version 5.2.1", Solver::clingcon},
        {"zetesis 0.8.0 | Copyright (c) 2026 Gregory Gelfond | MIT License", Solver::zetesis},
        {"DLV 2.1.2", Solver::dlv},
        {"WASP 2.0", Solver::wasp},
    }));
    CAPTURE(banner);
    CHECK(mkatoms::recognise(banner) == solver);
}

TEST_CASE("a banner with any dotted version recognises its solver") {
    const auto [banner, solver] = GENERATE(table<std::string_view, Solver>({
        {"clingo version 6.0.0", Solver::clingo},
        {"clingcon version 5.3.0", Solver::clingcon},
        {"zetesis 1.0.0-dev | MIT License", Solver::zetesis},
        {"DLV 3.0.0", Solver::dlv},
        {"WASP 3.1", Solver::wasp},
    }));
    CAPTURE(banner);
    CHECK(mkatoms::recognise(banner) == solver);
}

TEST_CASE("a banner recognises its solver whatever follows its version") {
    const auto [banner, solver] = GENERATE(table<std::string_view, Solver>({
        {"clingo version 5.8.2 (release)", Solver::clingo},
        {"clingcon version 5.2.1-dev", Solver::clingcon},
        {"zetesis 0.8.0", Solver::zetesis},
        {"zetesis 0.8.0 x", Solver::zetesis},
        {"DLV 2.1 beta", Solver::dlv},
        {"WASP 2.0 [script: PYTHON]", Solver::wasp},
    }));
    CAPTURE(banner);
    CHECK(mkatoms::recognise(banner) == solver);
}

TEST_CASE("every recorded banner recognises its solver") {
    const Solver solver =
        GENERATE(Solver::clingo, Solver::clingcon, Solver::zetesis, Solver::dlv, Solver::wasp);
    const std::vector<std::string> cases = cases_recorded_from(solver);
    CHECK_FALSE(cases.empty());
    const std::vector<std::string> misread =
        cases | std::views::filter([solver](const std::string &recorded_case) {
            return !holds_recognised_expectations(recorded_case) &&
                   first_non_blank_line(recorded_case).and_then([](const std::string &line) {
                       return mkatoms::recognise(line);
                   }) != solver;
        }) |
        std::ranges::to<std::vector>();
    CHECK(misread == std::vector<std::string>{});
}

TEST_CASE("the first line of each case that holds the expectations of its reading by recognition "
          "recognises no solver") {
    const std::vector<std::string> cases = recorded_cases() |
                                           std::views::filter([](const std::string &recorded_case) {
                                               return holds_recognised_expectations(recorded_case);
                                           }) |
                                           std::ranges::to<std::vector>();
    CHECK_FALSE(cases.empty());
    for (const std::string &recorded_case : cases) {
        CAPTURE(recorded_case);
        CHECK_FALSE(first_non_blank_line(recorded_case).and_then([](const std::string &line) {
            return mkatoms::recognise(line);
        }));
    }
}

TEST_CASE("a clasp answer header without a preamble is read as clingcon") {
    CHECK(mkatoms::recognise("Answer: 1 (Time: 0.000s)") == Solver::clingcon);
}

TEST_CASE("an answer header without a time is not recognised") {
    const std::string_view header = GENERATE("Answer: 1", "Answer: 12", "Answer: 1 (Time: 0.000s");
    CAPTURE(header);
    CHECK_FALSE(mkatoms::recognise(header).has_value());
}

TEST_CASE("a brace line without a preamble is read as dlv") {
    const std::string_view line = GENERATE("{a, b}", "{}");
    CHECK(mkatoms::recognise(line) == Solver::dlv);
}

TEST_CASE("a program line is not recognised") {
    CHECK_FALSE(mkatoms::recognise("a :- b.").has_value());
}

TEST_CASE("a line resembling a banner is not recognised") {
    const std::string_view line = GENERATE(
        "clingo version release", "", "clingo version", "clingo 5.8.2", "clingo version 5",
        "clingcon version 5.", "clingcon version .2", "zetesis f(\" |\")", "zetesis  | MIT License",
        "zetesis 0. |", "DLV 2", "DLV 2.", "DLV 2.x", "DLV x.1", "DLV .1", "DLV 2 x", "WASP 2",
        "WASP 2.", "WASP x.0", "WASP2.0", "answer: 1", "a, b}", "gringo version 5.8.2",
        "clingo release 5.8.2", "Zetesis 0.8.0 | MIT License", "clingo version 5x8");
    CAPTURE(line);
    CHECK_FALSE(mkatoms::recognise(line).has_value());
}

TEST_CASE("every solver name round-trips") {
    const auto [solver, name] = GENERATE(table<Solver, std::string_view>({
        {Solver::clingo, "clingo"},
        {Solver::clingcon, "clingcon"},
        {Solver::zetesis, "zetesis"},
        {Solver::dlv, "dlv"},
        {Solver::wasp, "wasp"},
    }));
    CHECK(mkatoms::row_of(solver).name == name);
    CHECK(mkatoms::solver_named(name) == solver);
}

TEST_CASE("the solver table names clingo, clingcon, zetesis, dlv and wasp, in that order") {
    CHECK(std::ranges::equal(
        mkatoms::solver_table() | std::views::transform(&mkatoms::SolverRow::name),
        std::vector<std::string_view>{"clingo", "clingcon", "zetesis", "dlv", "wasp"}));
}

TEST_CASE("an unknown solver name names no solver") {
    const std::string_view name = GENERATE("gringo", "Clingo", "dlv2", "");
    CAPTURE(name);
    CHECK_FALSE(mkatoms::solver_named(name).has_value());
}

TEST_CASE("a classifier reads the lines of the solver it was made for") {
    const auto [solver, classified] = GENERATE(table<Solver, std::vector<Classification>>({
        {Solver::clingo, {Cue::answer_begins, event::Entries{"a", space}, Cue::assignments_follow}},
        {Solver::clingcon,
         {Cue::answer_begins, event::Entries{"a", space}, Cue::assignments_follow}},
        {Solver::zetesis,
         {Cue::settled_answers_follow, event::Entries{"a", space},
          std::unexpected(LineRefusalKind::unrecognised_line)}},
        {Solver::dlv, {Cue::skipped, Cue::skipped, Cue::skipped}},
        {Solver::wasp, {Cue::skipped, Cue::skipped, Cue::skipped}},
    }));
    CAPTURE(solver);
    Classifier classifier{solver};
    CHECK(classify_lines(classifier, {"Answer: 1", "a", "Assignment:"}) == classified);
}

TEST_CASE("a classifier skips another solver's banner as the first non-blank line") {
    Classifier classifier{Solver::dlv};
    CHECK(classify_lines(classifier, {"WASP 2.0"}) == std::vector<Classification>{Cue::skipped});
}

TEST_CASE("another solver's banner after the conclusion is refused") {
    const std::string_view banner =
        GENERATE("DLV 2.1.2", "clingcon version 5.2.1",
                 "zetesis 0.8.0 | Copyright (c) 2026 Gregory Gelfond | MIT License", "WASP 2.0");
    CAPTURE(banner);
    Classifier classifier{Solver::clingo};
    CHECK(classify_lines(classifier, {"clingo version 5.8.2", "Reading from program.lp",
                                      "Solving...", "Answer: 1 (Time: 0.000s)", "a", "SATISFIABLE",
                                      "", "Models       : 1", "Calls        : 1", banner}) ==
          std::vector<Classification>{Cue::skipped, Cue::skipped, Cue::skipped, Cue::answer_begins,
                                      event::Entries{"a", space}, Cue::satisfiable, Cue::skipped,
                                      Cue::search_exhausted, Cue::skipped,
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
}

TEST_CASE("a banner in the detailed statistics is refused as an unrecognised line") {
    Classifier classifier{Solver::clingo};
    CHECK(classify_lines(classifier, {"clingo version 5.8.2", "Solving...", "UNSATISFIABLE", "",
                                      "Models       : 0", "============ Thread Stats ============",
                                      "clingo version 5.8.2"}) ==
          std::vector<Classification>{Cue::skipped, Cue::skipped, Cue::unsatisfiable, Cue::skipped,
                                      Cue::search_exhausted, Cue::skipped,
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
}

TEST_CASE("a banner after the first non-blank line is refused wherever it stands") {
    Classifier in_preamble{Solver::wasp};
    CHECK(classify_lines(in_preamble, {"WASP 2.0", "", "DLV 2.1.2"}) ==
          std::vector<Classification>{Cue::skipped, Cue::skipped,
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
    Classifier as_entry_line{Solver::clingo};
    CHECK(classify_lines(as_entry_line, {"clingo version 5.8.2", "Solving...",
                                         "Answer: 1 (Time: 0.000s)", "clingo version 5.8.2"}) ==
          std::vector<Classification>{Cue::skipped, Cue::skipped, Cue::answer_begins,
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
    Classifier after_entries{Solver::zetesis};
    CHECK(classify_lines(after_entries,
                         {"zetesis 0.8.0 | Copyright (c) 2026 Gregory Gelfond | MIT License",
                          "Answer: 1", "a", "clingcon version 5.2.1"}) ==
          std::vector<Classification>{Cue::skipped, Cue::settled_answers_follow,
                                      event::Entries{"a", space},
                                      std::unexpected(LineRefusalKind::unrecognised_line)});
}

TEST_CASE("an entry line that begins like a banner is read as entries") {
    const std::string_view entry_line = GENERATE("clingo version release", "zetesis f(\" |\")");
    CAPTURE(entry_line);
    const std::vector<std::string_view> clingo_transcript{"clingo version 5.8.2",
                                                          "Reading from program.lp",
                                                          "Solving...",
                                                          "Answer: 1 (Time: 0.000s)",
                                                          entry_line,
                                                          "SATISFIABLE"};
    const std::optional<Solver> recognised = mkatoms::recognise(clingo_transcript.front());
    REQUIRE(recognised == Solver::clingo);
    Classifier by_recognition{recognised.value()};
    CHECK(classify_lines(by_recognition, clingo_transcript) ==
          std::vector<Classification>{Cue::skipped, Cue::skipped, Cue::skipped, Cue::answer_begins,
                                      event::Entries{entry_line, space}, Cue::satisfiable});
    Classifier by_name{Solver::zetesis};
    CHECK(
        classify_lines(by_name, {"zetesis 0.8.0 | Copyright (c) 2026 Gregory Gelfond | MIT License",
                                 "Answer: 1", entry_line, "SATISFIABLE"}) ==
        std::vector<Classification>{Cue::skipped, Cue::settled_answers_follow,
                                    event::Entries{entry_line, space}, Cue::satisfiable});
}

TEST_CASE("a banner after blank lines is still the first non-blank line") {
    Classifier classifier{Solver::clingo};
    CHECK(classify_lines(classifier, {"", "clingo version 5.8.2", "Solving..."}) ==
          std::vector<Classification>{Cue::skipped, Cue::skipped, Cue::skipped});
}

TEST_CASE("a classifier's end is its solver's") {
    Classifier wasp{Solver::wasp};
    REQUIRE(
        classify_lines(wasp, {"WASP 2.0", "", "{a}"}) ==
        std::vector<Classification>{Cue::skipped, Cue::skipped, event::Entries{"a", comma_space}});
    CHECK(wasp.finish() == std::optional<Event>{Cue::satisfiable});
    Classifier clingo{Solver::clingo};
    REQUIRE(classify_lines(clingo, {"Answer: 1", "a"}) ==
            std::vector<Classification>{Cue::answer_begins, event::Entries{"a", space}});
    CHECK_FALSE(clingo.finish().has_value());
}
