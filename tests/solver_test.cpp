#include "mkatoms/solver.hpp"

#include "classify/classifier.hpp"
#include "classifying.hpp"
#include "mkatoms/entry.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"
#include "printing.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <expected>
#include <optional>
#include <string_view>
#include <vector>

namespace {

namespace event = mkatoms::event;
using mkatoms::Classifier;
using mkatoms::Event;
using mkatoms::RefusalKind;
using mkatoms::Solver;
using enum mkatoms::Separator;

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
    const std::string_view line =
        GENERATE("", "clingo version", "clingo 5.8.2", "zetesis 0.8.0", "zetesis  | MIT License",
                 "DLV 3.0.0", "WASP2.0", "answer: 1", "a, b}");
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
    CHECK(mkatoms::solver_name(solver) == name);
    CHECK(mkatoms::solver_named(name) == solver);
}

TEST_CASE("an unknown solver name names no solver") {
    const std::string_view name = GENERATE("gringo", "Clingo", "dlv2", "");
    CAPTURE(name);
    CHECK_FALSE(mkatoms::solver_named(name).has_value());
}

TEST_CASE("a classifier reads the lines of the solver it was made for") {
    const auto [solver, banner] = GENERATE(table<Solver, std::string_view>({
        {Solver::clingo, "clingo version 5.8.2"},
        {Solver::clingcon, "clingcon version 5.2.1"},
        {Solver::zetesis, "zetesis 0.8.0 | Copyright (c) 2026 Gregory Gelfond | MIT License"},
        {Solver::dlv, "DLV 2.1.2"},
        {Solver::wasp, "WASP 2.0"},
    }));
    Classifier classifier{solver};
    CHECK(classifier.solver() == solver);
    CHECK(classify_lines(classifier, {banner}) == std::vector<Classified>{event::Preamble{}});
}

TEST_CASE("a classifier refuses another solver's banner") {
    Classifier classifier{Solver::dlv};
    CHECK(classify_lines(classifier, {"WASP 2.0"}) ==
          std::vector<Classified>{std::unexpected(RefusalKind::unrecognised_line)});
}

TEST_CASE("a classifier's end is its solver's") {
    Classifier wasp{Solver::wasp};
    REQUIRE(classify_lines(wasp, {"WASP 2.0", "", "{a}"}) ==
            std::vector<Classified>{event::Preamble{}, event::Preamble{},
                                    event::Entries{"a", comma_space}});
    CHECK(wasp.finish() == std::optional<Event>{event::Satisfiable{}});
    Classifier clingo{Solver::clingo};
    REQUIRE(classify_lines(clingo, {"Answer: 1", "a"}) ==
            std::vector<Classified>{event::AnswerBegins{}, event::Entries{"a", space}});
    CHECK_FALSE(clingo.finish().has_value());
}
