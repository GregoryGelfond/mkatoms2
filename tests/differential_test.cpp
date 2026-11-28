#include "mkatoms/assembler.hpp"
#include "mkatoms/solver.hpp"
#include "mkatoms/view.hpp"
#include "running.hpp"
#include "transcribing.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace {

using mkatoms::Form;
using mkatoms::Selection;
using mkatoms::Wrapping;

// An option set that mkatoms and 2.20 both take: its arguments, and the selection, form and
// wrapping it gives.
struct OptionSet {
    std::string_view arguments;
    Selection selection;
    Form form;
    Wrapping wrapping;
};

// The option sets that mkatoms and 2.20 both take.
constexpr std::array option_sets{
    OptionSet{.arguments = "",
              .selection = Selection::optimal,
              .form = Form::plain,
              .wrapping = Wrapping::none},
    OptionSet{.arguments = "-a",
              .selection = Selection::optimal,
              .form = Form::facts,
              .wrapping = Wrapping::none},
    OptionSet{.arguments = "-n",
              .selection = Selection::optimal,
              .form = Form::plain,
              .wrapping = Wrapping::none},
    OptionSet{.arguments = "-x",
              .selection = Selection::every_reported,
              .form = Form::plain,
              .wrapping = Wrapping::none},
    OptionSet{.arguments = "-m",
              .selection = Selection::optimal,
              .form = Form::plain,
              .wrapping = Wrapping::meta_model},
    OptionSet{.arguments = "-m -a",
              .selection = Selection::optimal,
              .form = Form::facts,
              .wrapping = Wrapping::meta_model},
};

// A part of the option sets: all of them, those of one selection, or those of one form.
enum class Part : std::uint8_t { all, optimal, every_reported, facts, plain };

// Whether an option set lies in a part of the option sets.
bool lies_in(Part part, const OptionSet &option_set) {
    switch (part) {
    case Part::all:
        return true;
    case Part::optimal:
        return option_set.selection == Selection::optimal;
    case Part::every_reported:
        return option_set.selection == Selection::every_reported;
    case Part::facts:
        return option_set.form == Form::facts;
    case Part::plain:
        return option_set.form == Form::plain;
    }
    std::unreachable();
}

// A recorded case that 2.20 reads right under a part of the option sets.
struct Compared {
    std::string_view recorded_case;
    Part option_sets;
};

// The recorded cases that 2.20 reads right, each under the part of the option sets it reads right.
constexpr std::array compared{
    Compared{.recorded_case = "clingo/empty", .option_sets = Part::all},
    Compared{.recorded_case = "clingo/enumeration", .option_sets = Part::all},
    Compared{.recorded_case = "clingo/first-model", .option_sets = Part::all},
    Compared{.recorded_case = "clingo/opt", .option_sets = Part::all},
    Compared{.recorded_case = "clingo/opt-enum", .option_sets = Part::every_reported},
    Compared{.recorded_case = "clingo/opt-enum-quiet", .option_sets = Part::every_reported},
    Compared{.recorded_case = "clingo/opt-enum-ties", .option_sets = Part::every_reported},
    Compared{.recorded_case = "clingo/optn", .option_sets = Part::every_reported},
    Compared{.recorded_case = "clingo/optn-quiet", .option_sets = Part::every_reported},
    Compared{.recorded_case = "clingo/quiet", .option_sets = Part::every_reported},
    Compared{.recorded_case = "clingo/shown-terms", .option_sets = Part::plain},
    Compared{.recorded_case = "clingo/solve-limit", .option_sets = Part::all},
    Compared{.recorded_case = "clingo/unsat", .option_sets = Part::all},
    Compared{.recorded_case = "dlv/empty", .option_sets = Part::all},
    Compared{.recorded_case = "dlv/enumeration", .option_sets = Part::all},
    Compared{.recorded_case = "dlv/opt", .option_sets = Part::all},
    Compared{.recorded_case = "dlv/opt-all", .option_sets = Part::every_reported},
    Compared{.recorded_case = "dlv/optn", .option_sets = Part::every_reported},
    Compared{.recorded_case = "dlv/unsat", .option_sets = Part::all},
    Compared{.recorded_case = "synthetic/crlf", .option_sets = Part::all},
    Compared{.recorded_case = "wasp/empty", .option_sets = Part::all},
    Compared{.recorded_case = "wasp/enumeration", .option_sets = Part::all},
    Compared{.recorded_case = "wasp/opt", .option_sets = Part::every_reported},
    Compared{.recorded_case = "wasp/opt-all", .option_sets = Part::every_reported},
    Compared{.recorded_case = "wasp/opt-restated", .option_sets = Part::every_reported},
    Compared{.recorded_case = "wasp/optn", .option_sets = Part::all},
    Compared{.recorded_case = "wasp/query", .option_sets = Part::all},
    Compared{.recorded_case = "wasp/unsat", .option_sets = Part::all},
};

// The differences between 2.20 and mkatoms that leave a run out of the comparison.
constexpr std::string_view predates_zetesis = "2.20 predates zetesis";
constexpr std::string_view assignments_as_tokens =
    "2.20 writes clingcon's assignments as tokens such as x=1";
constexpr std::string_view last_of_optn = "2.20 writes only the last answer set of clingo's optN";
constexpr std::string_view every_brace_answer_set =
    "2.20 writes every answer set that DLV 2 and WASP report, suboptimal and restated ones too";
constexpr std::string_view shown_terms_with_periods =
    "2.20 writes shown terms under -a as non-facts, such as 3., and -3 as neg(3)";
constexpr std::string_view inconclusive_as_complete =
    "2.20 treats an inconclusive run like a complete one";
constexpr std::string_view refused_as_complete =
    "2.20 treats a transcript that mkatoms refuses like a complete run";

// A recorded case that 2.20 does not read right under a part of the option sets, and the
// difference between 2.20 and mkatoms that is the reason.
struct LeftOut {
    std::string_view recorded_case;
    Part option_sets;
    std::string_view reason;
};

// The recorded cases that 2.20 does not read right, each under the part of the option sets it does
// not read right, and why.
constexpr std::array left_out{
    LeftOut{.recorded_case = "clingcon/assignments",
            .option_sets = Part::all,
            .reason = assignments_as_tokens},
    LeftOut{.recorded_case = "clingcon/minimize",
            .option_sets = Part::all,
            .reason = assignments_as_tokens},
    LeftOut{.recorded_case = "clingcon/minimize-limited",
            .option_sets = Part::all,
            .reason = assignments_as_tokens},
    LeftOut{.recorded_case = "clingcon/quiet-last-cost",
            .option_sets = Part::all,
            .reason = assignments_as_tokens},
    LeftOut{.recorded_case = "clingcon/second-cost",
            .option_sets = Part::all,
            .reason = assignments_as_tokens},
    LeftOut{
        .recorded_case = "clingo/brave", .option_sets = Part::all, .reason = refused_as_complete},
    LeftOut{.recorded_case = "clingo/brave-quiet",
            .option_sets = Part::all,
            .reason = refused_as_complete},
    LeftOut{.recorded_case = "clingo/cautious",
            .option_sets = Part::all,
            .reason = refused_as_complete},
    LeftOut{.recorded_case = "clingo/cautious-query",
            .option_sets = Part::all,
            .reason = refused_as_complete},
    LeftOut{.recorded_case = "clingo/cautious-quiet",
            .option_sets = Part::all,
            .reason = refused_as_complete},
    LeftOut{.recorded_case = "clingo/interrupted",
            .option_sets = Part::all,
            .reason = inconclusive_as_complete},
    LeftOut{.recorded_case = "clingo/multishot",
            .option_sets = Part::all,
            .reason = refused_as_complete},
    LeftOut{.recorded_case = "clingo/opt-enum",
            .option_sets = Part::optimal,
            .reason = refused_as_complete},
    LeftOut{.recorded_case = "clingo/opt-enum-quiet",
            .option_sets = Part::optimal,
            .reason = refused_as_complete},
    LeftOut{.recorded_case = "clingo/opt-enum-ties",
            .option_sets = Part::optimal,
            .reason = refused_as_complete},
    LeftOut{.recorded_case = "clingo/opt-limited",
            .option_sets = Part::all,
            .reason = inconclusive_as_complete},
    LeftOut{.recorded_case = "clingo/optn", .option_sets = Part::optimal, .reason = last_of_optn},
    LeftOut{
        .recorded_case = "clingo/optn-quiet", .option_sets = Part::optimal, .reason = last_of_optn},
    LeftOut{.recorded_case = "clingo/quiet",
            .option_sets = Part::optimal,
            .reason = refused_as_complete},
    LeftOut{.recorded_case = "clingo/quiet-costs-no-models",
            .option_sets = Part::all,
            .reason = refused_as_complete},
    LeftOut{.recorded_case = "clingo/quiet-costs-only",
            .option_sets = Part::all,
            .reason = refused_as_complete},
    LeftOut{.recorded_case = "clingo/quiet-last-cost",
            .option_sets = Part::all,
            .reason = refused_as_complete},
    LeftOut{.recorded_case = "clingo/quiet-no-models",
            .option_sets = Part::all,
            .reason = refused_as_complete},
    LeftOut{.recorded_case = "clingo/quiet-optimum-cost",
            .option_sets = Part::all,
            .reason = refused_as_complete},
    LeftOut{.recorded_case = "clingo/shown-terms",
            .option_sets = Part::facts,
            .reason = shown_terms_with_periods},
    LeftOut{.recorded_case = "clingo/time-limit",
            .option_sets = Part::all,
            .reason = inconclusive_as_complete},
    LeftOut{.recorded_case = "clingo/unknown",
            .option_sets = Part::all,
            .reason = inconclusive_as_complete},
    LeftOut{.recorded_case = "clingo/verbosity-0",
            .option_sets = Part::all,
            .reason = refused_as_complete},
    LeftOut{.recorded_case = "clingo/verbosity-2",
            .option_sets = Part::all,
            .reason = refused_as_complete},
    LeftOut{.recorded_case = "dlv/opt-all",
            .option_sets = Part::optimal,
            .reason = every_brace_answer_set},
    LeftOut{.recorded_case = "dlv/optn",
            .option_sets = Part::optimal,
            .reason = every_brace_answer_set},
    LeftOut{.recorded_case = "dlv/parse-error",
            .option_sets = Part::all,
            .reason = inconclusive_as_complete},
    LeftOut{.recorded_case = "synthetic/concatenated",
            .option_sets = Part::all,
            .reason = refused_as_complete},
    LeftOut{.recorded_case = "synthetic/crlf-blank-lines",
            .option_sets = Part::all,
            .reason = inconclusive_as_complete},
    LeftOut{.recorded_case = "synthetic/empty-input",
            .option_sets = Part::all,
            .reason = inconclusive_as_complete},
    LeftOut{.recorded_case = "synthetic/malformed-entry-after-output",
            .option_sets = Part::all,
            .reason = refused_as_complete},
    LeftOut{.recorded_case = "synthetic/multishot",
            .option_sets = Part::all,
            .reason = refused_as_complete},
    LeftOut{.recorded_case = "synthetic/not-solver-output",
            .option_sets = Part::all,
            .reason = refused_as_complete},
    LeftOut{.recorded_case = "synthetic/truncated",
            .option_sets = Part::all,
            .reason = inconclusive_as_complete},
    LeftOut{.recorded_case = "synthetic/zetesis-optimum-proved",
            .option_sets = Part::all,
            .reason = predates_zetesis},
    LeftOut{.recorded_case = "synthetic/zetesis-publication-incomplete",
            .option_sets = Part::all,
            .reason = predates_zetesis},
    LeftOut{.recorded_case = "wasp/opt",
            .option_sets = Part::optimal,
            .reason = every_brace_answer_set},
    LeftOut{.recorded_case = "wasp/opt-all",
            .option_sets = Part::optimal,
            .reason = every_brace_answer_set},
    LeftOut{.recorded_case = "wasp/opt-restated",
            .option_sets = Part::optimal,
            .reason = every_brace_answer_set},
    LeftOut{.recorded_case = "zetesis/empty", .option_sets = Part::all, .reason = predates_zetesis},
    LeftOut{.recorded_case = "zetesis/enumeration",
            .option_sets = Part::all,
            .reason = predates_zetesis},
    LeftOut{.recorded_case = "zetesis/first-model",
            .option_sets = Part::all,
            .reason = predates_zetesis},
    LeftOut{.recorded_case = "zetesis/opt", .option_sets = Part::all, .reason = predates_zetesis},
    LeftOut{.recorded_case = "zetesis/tied-optima",
            .option_sets = Part::all,
            .reason = predates_zetesis},
    LeftOut{.recorded_case = "zetesis/time-limit",
            .option_sets = Part::all,
            .reason = predates_zetesis},
    LeftOut{.recorded_case = "zetesis/unsat", .option_sets = Part::all, .reason = predates_zetesis},
};

// A run of mkatoms and 2.20 compared: a recorded case and an option set.
struct ComparedRun {
    std::string_view recorded_case;
    OptionSet option_set;
};

// Returns the option sets that lie in a part.
auto option_sets_in(Part part) {
    return option_sets | std::views::filter([part](const OptionSet &option_set) {
               return lies_in(part, option_set);
           });
}

// Returns the runs compared, a recorded case with each option set that 2.20 reads it right under.
std::vector<ComparedRun> compared_runs() {
    return compared | std::views::transform([](const Compared &entry) {
               return option_sets_in(entry.option_sets) |
                      std::views::transform([&entry](const OptionSet &option_set) {
                          return ComparedRun{.recorded_case = entry.recorded_case,
                                             .option_set = option_set};
                      });
           }) |
           std::views::join | std::ranges::to<std::vector>();
}

// Returns the name of a recorded case run with an option set, such as clingo/opt with '-m -a'.
std::string run_name(std::string_view recorded_case, const OptionSet &option_set) {
    return std::string{recorded_case} + " with '" + std::string{option_set.arguments} + "'";
}

// Returns the names of a recorded case run with each option set in a part.
std::vector<std::string> run_names(std::string_view recorded_case, Part part) {
    return option_sets_in(part) |
           std::views::transform([recorded_case](const OptionSet &option_set) {
               return run_name(recorded_case, option_set);
           }) |
           std::ranges::to<std::vector>();
}

// Returns the names of the runs that the tables name, compared or left out, in order, each as many
// times as an entry names it.
std::vector<std::string> named_runs() {
    std::vector<std::string> named = compared | std::views::transform([](const Compared &entry) {
                                         return run_names(entry.recorded_case, entry.option_sets);
                                     }) |
                                     std::views::join | std::ranges::to<std::vector>();
    named.append_range(left_out | std::views::transform([](const LeftOut &entry) {
                           return run_names(entry.recorded_case, entry.option_sets);
                       }) |
                       std::views::join);
    std::ranges::sort(named);
    return named;
}

// Returns the names of every recorded case run with every option set, in order.
std::vector<std::string> recorded_runs() {
    std::vector<std::string> recorded = recorded_cases() |
                                        std::views::transform([](const std::string &recorded_case) {
                                            return run_names(recorded_case, Part::all);
                                        }) |
                                        std::views::join | std::ranges::to<std::vector>();
    std::ranges::sort(recorded);
    return recorded;
}

// The start of the atom holds_in(E,K) that the meta-model writes for an entry E.
constexpr std::string_view meta_model_atom_start = "holds_in(";

// Returns a line that 2.20 writes with K counted from 1, as mkatoms counts it: holds_in(E,K) as
// holds_in(E,K+1), and any other line as it is.
std::string line_counting_from_one(std::string_view line) {
    if (!line.starts_with(meta_model_atom_start)) {
        return std::string{line};
    }
    const std::size_t k_start = line.rfind(',') + 1;
    const std::size_t k_end = line.rfind(')');
    const std::string_view k_text = line.substr(k_start, k_end - k_start);
    std::uint64_t k{};
    const auto [end, error] =
        std::from_chars(std::to_address(k_text.begin()), std::to_address(k_text.end()), k);
    REQUIRE(error == std::errc{});
    REQUIRE(end == std::to_address(k_text.end()));
    return std::string{line.substr(0, k_start)} + std::to_string(k + 1) +
           std::string{line.substr(k_end)};
}

// Returns the output of 2.20 with K counted from 1, as mkatoms counts it, if the option set writes
// the meta-model; any other output as it is.
std::string with_k_from_one(std::string_view output, const OptionSet &option_set) {
    if (option_set.wrapping != Wrapping::meta_model) {
        return std::string{output};
    }
    return output | std::views::split('\n') | std::views::transform([](const auto &line) {
               return line_counting_from_one(std::string_view{line});
           }) |
           std::views::join_with('\n') | std::ranges::to<std::string>();
}

// Returns the arguments that run mkatoms on a recorded case with an option set: the solver it was
// recorded from, if any, then the option set's.
std::string mkatoms_arguments(std::string_view recorded_case, const OptionSet &option_set) {
    const std::optional<mkatoms::Solver> solver = recorded_solver(recorded_case);
    const std::string named_solver =
        solver ? "-s " + std::string{mkatoms::solver_name(*solver)} + " " : std::string{};
    return named_solver + std::string{option_set.arguments};
}

} // namespace

TEST_CASE("mkatoms agrees with 2.20 where 2.20 is right") {
    const auto [recorded_case, option_set] = GENERATE(from_range(compared_runs()));
    DYNAMIC_SECTION("mkatoms and 2.20 agree on " << run_name(recorded_case, option_set)) {
        const std::filesystem::path transcript = recorded_file_path(recorded_case, "output.txt");
        const Run ours =
            run_program(MKATOMS_BINARY, mkatoms_arguments(recorded_case, option_set), transcript);
        const Run theirs = run_program(MKATOMS220_BINARY, option_set.arguments, transcript);
        CHECK(ours.output == with_k_from_one(theirs.output, option_set));
        CHECK(ours.diagnostics == theirs.diagnostics);
        CHECK(ours.exit_status == theirs.exit_status);
    }
}

TEST_CASE("every recorded case is compared with 2.20 or left out for a reason, per option set") {
    const std::vector<std::string> named = named_runs();
    const std::vector<std::string> recorded = recorded_runs();
    std::vector<std::string> unaccounted;
    std::ranges::set_difference(recorded, named, std::back_inserter(unaccounted));
    std::vector<std::string> surplus;
    std::ranges::set_difference(named, recorded, std::back_inserter(surplus));
    CHECK(unaccounted == std::vector<std::string>{});
    CHECK(surplus == std::vector<std::string>{});
}
