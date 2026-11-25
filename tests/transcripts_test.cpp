#include "mkatoms/transcribe.hpp"

#include "mkatoms/assembler.hpp"
#include "mkatoms/io.hpp"
#include "mkatoms/refusal.hpp"
#include "mkatoms/solver.hpp"
#include "printing.hpp" // IWYU pragma: keep
#include "transcribing.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace {

using mkatoms::Options;
using mkatoms::RefusalKind;
using mkatoms::Selection;
using mkatoms::Status;

// What a recorded case gives under a selection: the files holding its output and its status.
struct Expectation {
    Selection selection;
    std::string_view output_file;
    std::string_view status_file;
};

// The expectations of every recorded case, one for each selection.
constexpr std::array expectations{
    Expectation{Selection::optimal, "expected-optimal.txt", "expected-status"},
    Expectation{Selection::every_reported, "expected-all.txt", "expected-status-all"},
};

// The directory of the cases that no solver recorded.
constexpr std::string_view synthetic_cases = "synthetic";

// A read size that splits most lines of a transcript across reads.
constexpr std::size_t small_chunk_bytes = 7;

// What transcribing a recorded case gave: the bytes it wrote, and its result as a status file
// spells it.
struct Reading {
    std::string output;
    std::string result;
};

// Whether a directory entry is a directory.
bool is_directory(const std::filesystem::directory_entry &entry) { return entry.is_directory(); }

// Returns the cases recorded in a directory of cases, such as clingo/opt, one per directory.
std::vector<std::string> cases_in(const std::filesystem::path &directory) {
    const std::string name = directory.filename().string();
    return std::filesystem::directory_iterator{directory} | std::views::filter(is_directory) |
           std::views::transform([&name](const std::filesystem::directory_entry &entry) {
               return name + "/" + entry.path().filename().string();
           }) |
           std::ranges::to<std::vector>();
}

// Returns every recorded case, such as clingo/opt, in order.
std::vector<std::string> recorded_cases() {
    std::vector<std::string> cases =
        std::filesystem::directory_iterator{std::filesystem::path{MKATOMS_TRANSCRIPTS_DIR}} |
        std::views::filter(is_directory) |
        std::views::transform([](const std::filesystem::directory_entry &directory) {
            return cases_in(directory.path());
        }) |
        std::views::join | std::ranges::to<std::vector>();
    std::ranges::sort(cases);
    return cases;
}

// Returns the solver a case was recorded from, which only a synthetic case has none of.
std::optional<mkatoms::Solver> recorded_solver(std::string_view recorded_case) {
    const std::string_view directory = recorded_case.substr(0, recorded_case.find('/'));
    if (directory == synthetic_cases) {
        return std::nullopt;
    }
    const std::optional<mkatoms::Solver> solver = mkatoms::solver_named(directory);
    REQUIRE(solver.has_value());
    return solver;
}

// Returns a status as a status file spells it.
std::string_view status_text(Status status) {
    switch (status) {
    case Status::conclusive:
        return "conclusive";
    case Status::no_conclusion:
        return "no_conclusion";
    case Status::unknown:
        return "unknown";
    case Status::truncated:
        return "truncated";
    case Status::cut_short:
        return "cut_short";
    case Status::optimality_unproven:
        return "optimality_unproven";
    }
    std::unreachable();
}

// Returns a refusal kind as a status file spells it.
std::string_view kind_text(RefusalKind kind) {
    switch (kind) {
    case RefusalKind::unrecognised_input:
        return "unrecognised_input";
    case RefusalKind::contradicting_banner:
        return "contradicting_banner";
    case RefusalKind::unrecognised_line:
        return "unrecognised_line";
    case RefusalKind::malformed_entry:
        return "malformed_entry";
    case RefusalKind::malformed_assignment:
        return "malformed_assignment";
    case RefusalKind::malformed_cost:
        return "malformed_cost";
    case RefusalKind::cost_out_of_range:
        return "cost_out_of_range";
    case RefusalKind::cost_shape_changed:
        return "cost_shape_changed";
    case RefusalKind::cost_worsened:
        return "cost_worsened";
    case RefusalKind::better_after_settled:
        return "better_after_settled";
    case RefusalKind::unsupported_mode:
        return "unsupported_mode";
    case RefusalKind::shown_term_as_fact:
        return "shown_term_as_fact";
    }
    std::unreachable();
}

// Returns a transcription's result as a status file spells it: the run's status, or the refusal's
// kind and line.
std::string result_text(const std::expected<mkatoms::Report, mkatoms::Failure> &result) {
    if (result) {
        return std::string{status_text(result->outcome.status)};
    }
    if (const auto *refusal = std::get_if<mkatoms::Refusal>(&result.error())) {
        return "refused " + std::string{kind_text(refusal->kind)} + " " +
               std::to_string(refusal->line);
    }
    return "I/O failure: " + std::get<mkatoms::IoFailure>(result.error()).what;
}

// Returns the first line of a text, without its newline.
std::string first_line(const std::string &text) { return text.substr(0, text.find('\n')); }

// Transcribes a recorded case under options, served in reads of at most chunk_bytes.
Reading reading_of(std::string_view recorded_case, const Options &options,
                   std::size_t chunk_bytes = mkatoms::io_chunk_bytes) {
    Transcribed transcription =
        transcribed(recorded_file(recorded_case, "output.txt"), options, chunk_bytes);
    return Reading{std::move(transcription.output), result_text(transcription.result)};
}

} // namespace

TEST_CASE("each recorded transcript is read as expected") {
    const std::string recorded_case = GENERATE(from_range(recorded_cases()));
    DYNAMIC_SECTION("transcript " << recorded_case << " is read as expected") {
        for (const Expectation &expectation : expectations) {
            CAPTURE(expectation.selection);
            const Reading named =
                reading_of(recorded_case, {.solver = recorded_solver(recorded_case),
                                           .selection = expectation.selection});
            CHECK(named.output == recorded_file(recorded_case, expectation.output_file));
            CHECK(named.result ==
                  first_line(recorded_file(recorded_case, expectation.status_file)));
            const Reading recognised =
                reading_of(recorded_case, {.selection = expectation.selection});
            CHECK(recognised.output == named.output);
            CHECK(recognised.result == named.result);
            const Reading in_small_reads = reading_of(
                recorded_case,
                {.solver = recorded_solver(recorded_case), .selection = expectation.selection},
                small_chunk_bytes);
            CHECK(in_small_reads.output == named.output);
            CHECK(in_small_reads.result == named.result);
        }
    }
}
