#include "running.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

namespace {

// The usage that the measurement script writes for a command line that is not one build directory
// holding the programs it runs.
constexpr std::string_view usage = "usage: sh bench/measure.sh BUILD-DIRECTORY\n";

// The programs that the measurement script runs, as their paths in a build directory.
constexpr std::array<std::string_view, 4> programs_run{
    "mkatoms", "tests/mkatoms220/mkatoms220", "bench/stages_bench", "bench/generate_transcript"};

// Runs the measurement script with arguments, as the shell spells them.
Run run_measurement_script(const std::string &arguments) {
    return run_program("/bin/sh", shell_quoted(MEASURE_SCRIPT) + " " + arguments, "/dev/null");
}

// Places at a path an executable file that fails when it runs, making the directories it lies in.
void place_failing_program(const std::filesystem::path &path) {
    std::filesystem::create_directories(path.parent_path());
    write_file(path, "exit 1\n");
    std::filesystem::permissions(path, std::filesystem::perms::owner_exec,
                                 std::filesystem::perm_options::add);
}

// Returns the path of everything in a directory, relative to it, in order.
std::vector<std::string> contents_of_directory(const std::filesystem::path &directory) {
    std::vector<std::string> paths =
        std::filesystem::recursive_directory_iterator{directory} |
        std::views::transform([&directory](const std::filesystem::directory_entry &entry) {
            return entry.path().lexically_relative(directory).generic_string();
        }) |
        std::ranges::to<std::vector>();
    std::ranges::sort(paths);
    return paths;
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

TEST_CASE("the measurement script fails on a build directory without one of its programs, and "
          "creates nothing in it") {
    const std::string_view missing = GENERATE(from_range(programs_run));
    CAPTURE(missing);
    const TemporaryDirectory directory;
    for (const std::string_view program :
         programs_run |
             std::views::filter([missing](std::string_view each) { return each != missing; })) {
        place_failing_program(directory.file(program));
    }
    const std::vector<std::string> contents = contents_of_directory(directory.path());
    const Run run = run_measurement_script(shell_quoted(directory.path()));
    CHECK(run.exit_status == EXIT_FAILURE);
    CHECK(run.output.empty());
    CHECK(run.diagnostics == usage);
    CHECK(contents_of_directory(directory.path()) == contents);
}
