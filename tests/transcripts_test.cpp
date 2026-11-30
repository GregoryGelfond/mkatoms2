#include "transcribe.hpp"

#include "assembler.hpp"
#include "classify/solvers.hpp"
#include "io.hpp"
#include "overloaded.hpp"
#include "printing.hpp" // IWYU pragma: keep
#include "refusal.hpp"
#include "transcribing.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <array>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace {

using mkatoms::LineRefusalKind;
using mkatoms::Options;
using mkatoms::RefusalKind;
using mkatoms::Selection;
using mkatoms::Status;

// What a recorded case gives under a selection: the files holding its output and its status with
// its solver named, and those of its reading by recognition where that reading differs.
struct Expectation {
    std::string_view output_file;
    std::string_view status_file;
    std::string_view recognised_output_file;
    std::string_view recognised_status_file;
};

// What every recorded case gives under the optimal selection.
constexpr Expectation optimal_expectation{.output_file = "expected-optimal.txt",
                                          .status_file = "expected-status",
                                          .recognised_output_file =
                                              "expected-optimal-recognised.txt",
                                          .recognised_status_file = "expected-status-recognised"};

// What a recorded case gives under every reported answer set, which it holds only where that
// differs from what it gives under the optimal selection.
constexpr Expectation every_reported_expectation{
    .output_file = "expected-all.txt",
    .status_file = "expected-status-all",
    .recognised_output_file = "expected-all-recognised.txt",
    .recognised_status_file = "expected-status-all-recognised"};

// The selections that every recorded case is read under.
constexpr std::array selections{Selection::optimal, Selection::every_reported};

// A read size that splits most lines of a transcript across reads.
constexpr std::size_t small_chunk_bytes = 7;

// What transcribing a recorded case gave: the bytes it wrote, and its result as a status file
// spells it.
struct Reading {
    std::string output;
    std::string result;
};

// Returns a status as a status file spells it.
std::string_view status_text(Status status) {
    switch (status) {
    case Status::conclusive:
        return "conclusive";
    case Status::no_input:
        return "no_input";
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

// Returns a kind of line that mkatoms refuses to read, as a status file spells it.
std::string_view line_kind_text(LineRefusalKind kind) {
    switch (kind) {
    case LineRefusalKind::unrecognised_input:
        return "unrecognised_input";
    case LineRefusalKind::contradicting_banner:
        return "contradicting_banner";
    case LineRefusalKind::unrecognised_line:
        return "unrecognised_line";
    case LineRefusalKind::malformed_entry:
        return "malformed_entry";
    case LineRefusalKind::malformed_assignment:
        return "malformed_assignment";
    case LineRefusalKind::malformed_cost:
        return "malformed_cost";
    case LineRefusalKind::cost_out_of_range:
        return "cost_out_of_range";
    case LineRefusalKind::cost_shape_changed:
        return "cost_shape_changed";
    case LineRefusalKind::cost_worsened:
        return "cost_worsened";
    case LineRefusalKind::better_after_settled:
        return "better_after_settled";
    case LineRefusalKind::unsupported_mode:
        return "unsupported_mode";
    }
    std::unreachable();
}

// Returns a refusal kind as a status file spells it.
std::string_view kind_text(const RefusalKind &kind) {
    return std::visit(
        mkatoms::Overloaded{
            [](LineRefusalKind line_kind) { return line_kind_text(line_kind); },
            [](const mkatoms::ShownTermAsFact &) -> std::string_view { return "ShownTermAsFact"; }},
        kind);
}

// Returns a transcription's result as a status file spells it: the run's status, or the refusal's
// kind and line.
std::string result_text(const std::expected<mkatoms::Outcome, mkatoms::Failure> &result) {
    if (result) {
        return std::string{status_text(result->status)};
    }
    if (const auto *refusal = std::get_if<mkatoms::Refusal>(&result.error())) {
        return "refused " + std::string{kind_text(refusal->kind)} + " " +
               std::to_string(refusal->line);
    }
    return "I/O failure: " + mkatoms::describe(std::get<mkatoms::IoFailure>(result.error()));
}

// Returns the output that a file of a recorded case holds, which is none where the case holds no
// such file.
std::string recorded_output(std::string_view recorded_case, std::string_view name) {
    if (!std::filesystem::exists(recorded_file_path(recorded_case, name))) {
        return {};
    }
    return recorded_file(recorded_case, name);
}

// Returns what a recorded case gives under a selection.
Expectation expectation_of(std::string_view recorded_case, Selection selection) {
    if (selection == Selection::every_reported &&
        std::filesystem::exists(
            recorded_file_path(recorded_case, every_reported_expectation.status_file))) {
        return every_reported_expectation;
    }
    return optimal_expectation;
}

// Returns the first line of a text, without its newline.
std::string first_line(const std::string &text) { return text.substr(0, text.find('\n')); }

// Transcribes a recorded case under options, served in reads of at most chunk_bytes.
Reading reading_of(std::string_view recorded_case, const Options &options,
                   std::size_t chunk_bytes = mkatoms::io_chunk_bytes) {
    Transcribed transcription =
        transcribed(recorded_file(recorded_case, "output.txt"), options, chunk_bytes);
    return Reading{.output = std::move(transcription.output),
                   .result = result_text(transcription.result)};
}

} // namespace

TEST_CASE("each recorded transcript is read as expected") {
    const std::string recorded_case = GENERATE(from_range(recorded_cases()));
    DYNAMIC_SECTION("transcript " << recorded_case << " is read as expected") {
        const std::optional<mkatoms::Solver> solver = recorded_solver(recorded_case);
        for (const Selection selection : selections) {
            CAPTURE(selection);
            const Expectation expectation = expectation_of(recorded_case, selection);
            const Options options{.solver = solver, .selection = selection};
            const Reading reading = reading_of(recorded_case, options);
            CHECK(reading.output == recorded_file(recorded_case, expectation.output_file));
            CHECK(reading.result ==
                  first_line(recorded_file(recorded_case, expectation.status_file)));
            if (solver.has_value()) {
                const Reading recognised = reading_of(recorded_case, {.selection = selection});
                if (holds_recognised_expectations(recorded_case)) {
                    CHECK(recognised.output ==
                          recorded_output(recorded_case, expectation.recognised_output_file));
                    CHECK(recognised.result ==
                          first_line(
                              recorded_file(recorded_case, expectation.recognised_status_file)));
                } else {
                    CHECK(recognised.output == reading.output);
                    CHECK(recognised.result == reading.result);
                }
            }
            const Reading in_small_reads = reading_of(recorded_case, options, small_chunk_bytes);
            CHECK(in_small_reads.output == reading.output);
            CHECK(in_small_reads.result == reading.result);
        }
    }
}
