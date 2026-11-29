#include "running.hpp"
#include "transcript_shapes.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cstddef>
#include <cstdlib>
#include <limits>
#include <string>
#include <string_view>

namespace {

// The usage that the transcript generator writes for a command line it cannot read.
constexpr std::string_view usage =
    "usage: generate_transcript many-small|one-huge|strings|optimisation COUNT\n";

// The decimal spelling of one more than the largest std::size_t.
constexpr std::string_view count_past_the_largest = "18446744073709551616";
static_assert(std::numeric_limits<std::size_t>::max() == 18'446'744'073'709'551'615U);

// Runs the transcript generator with arguments, as the shell spells them.
Run run_generator(std::string_view arguments) {
    return run_program(GENERATE_TRANSCRIPT_BINARY, arguments, "/dev/null");
}

} // namespace

TEST_CASE("the transcript generator writes a transcript of the shape and count it is given",
          "[tool]") {
    const auto [arguments, shape, count] =
        GENERATE(table<std::string_view, TranscriptShape, std::size_t>({
            {"many-small 2", TranscriptShape::many_small, 2},
            {"one-huge 3", TranscriptShape::one_huge, 3},
            {"strings 1", TranscriptShape::strings, 1},
            {"optimisation 2", TranscriptShape::optimisation, 2},
        }));
    CAPTURE(arguments);
    const Run run = run_generator(arguments);
    CHECK(run.exit_status == EXIT_SUCCESS);
    CHECK(run.output == generated_transcript(shape, count));
    CHECK(run.diagnostics.empty());
}

TEST_CASE("the transcript generator fails on a count that is not a positive number in decimal "
          "digits",
          "[tool]") {
    const std::string_view count =
        GENERATE(as<std::string_view>{}, "0", "-1", "+1", "1x", "x", "''", "' 1'");
    CAPTURE(count);
    const Run run = run_generator("many-small " + std::string{count});
    CHECK(run.exit_status == EXIT_FAILURE);
    CHECK(run.output.empty());
    CHECK(run.diagnostics == usage);
}

TEST_CASE("the transcript generator fails on a count larger than the largest std::size_t",
          "[tool]") {
    const Run run = run_generator("many-small " + std::string{count_past_the_largest});
    CHECK(run.exit_status == EXIT_FAILURE);
    CHECK(run.output.empty());
    CHECK(run.diagnostics == usage);
}

TEST_CASE("the transcript generator fails on a shape it does not name", "[tool]") {
    const Run run = run_generator("huge 1");
    CHECK(run.exit_status == EXIT_FAILURE);
    CHECK(run.output.empty());
    CHECK(run.diagnostics == usage);
}

TEST_CASE("the transcript generator fails on anything but a shape and a count", "[tool]") {
    const std::string_view arguments =
        GENERATE(as<std::string_view>{}, "", "many-small", "many-small 1 1");
    CAPTURE(arguments);
    const Run run = run_generator(arguments);
    CHECK(run.exit_status == EXIT_FAILURE);
    CHECK(run.output.empty());
    CHECK(run.diagnostics == usage);
}

TEST_CASE("the transcript generator fails when it cannot write its transcript", "[tool]") {
    CHECK(exit_status_of(shell_quoted(GENERATE_TRANSCRIPT_BINARY) + " many-small 1 >&-") ==
          EXIT_FAILURE);
}
