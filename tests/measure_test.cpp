#include "running.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cstdlib>
#include <string>
#include <string_view>

namespace {

// The usage that the measurement script writes for a command line that is not one build directory.
constexpr std::string_view usage = "usage: sh bench/measure.sh BUILD-DIRECTORY\n";

} // namespace

TEST_CASE("the measurement script fails on anything but one build directory") {
    const std::string_view arguments =
        GENERATE(as<std::string_view>{}, "", "build --benchmark_format=json");
    CAPTURE(arguments);
    const Run run = run_program(
        "/bin/sh", shell_quoted(MEASURE_SCRIPT) + " " + std::string{arguments}, "/dev/null");
    CHECK(run.exit_status == EXIT_FAILURE);
    CHECK(run.output.empty());
    CHECK(run.diagnostics == usage);
}
