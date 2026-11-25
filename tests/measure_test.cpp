#include "running.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>

namespace {

// The usage that the measurement script writes for a command line that is not one build directory
// holding the programs it runs.
constexpr std::string_view usage = "usage: sh bench/measure.sh BUILD-DIRECTORY\n";

// Runs the measurement script with arguments, as the shell spells them.
Run run_measurement_script(const std::string &arguments) {
    return run_program("/bin/sh", shell_quoted(MEASURE_SCRIPT) + " " + arguments, "/dev/null");
}

} // namespace

TEST_CASE("the measurement script fails on anything but one build directory") {
    const std::string_view arguments =
        GENERATE(as<std::string_view>{}, "", "build --benchmark_format=json");
    CAPTURE(arguments);
    const Run run = run_measurement_script(std::string{arguments});
    CHECK(run.exit_status == EXIT_FAILURE);
    CHECK(run.output.empty());
    CHECK(run.diagnostics == usage);
}

TEST_CASE("the measurement script fails on a directory that is not a build directory, and creates "
          "nothing in it") {
    const TemporaryDirectory directory;
    const Run run = run_measurement_script(shell_quoted(directory.path()));
    CHECK(run.exit_status == EXIT_FAILURE);
    CHECK(run.output.empty());
    CHECK(run.diagnostics == usage);
    CHECK(std::filesystem::is_empty(directory.path()));
}
