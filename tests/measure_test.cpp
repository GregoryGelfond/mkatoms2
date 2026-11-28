#include "running.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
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

// Places at a path an executable file of a script, making the directories it lies in.
void place_program(const std::filesystem::path &path, std::string_view script) {
    std::filesystem::create_directories(path.parent_path());
    write_file(path, script);
    std::filesystem::permissions(path, std::filesystem::perms::owner_exec,
                                 std::filesystem::perm_options::add);
}

// Places at a path an executable file that fails when it runs, making the directories it lies in.
void place_failing_program(const std::filesystem::path &path) {
    place_program(path, "#!/bin/sh\nexit 1\n");
}

// A program that stands in for mkatoms and for mkatoms 2.20 alike: it reads its input and writes
// one line.
constexpr std::string_view transcribing_stand_in = "#!/bin/sh\ncat > /dev/null\necho written\n";

// A program that stands in for the transcript generator: it writes 1000 bytes.
constexpr std::string_view generating_stand_in = "#!/bin/sh\nprintf '%01000d' 0\n";

// A program that stands in for hyperfine: it exports, in hyperfine 2's shape, a mean time of
// 0.001 s for the first command it names and of 0.002 s for the second.
constexpr std::string_view hyperfine_stand_in = R"stand-in(#!/usr/bin/env python3
import json
import sys

arguments = sys.argv[1:]
export = arguments[arguments.index("--export-json") + 1]
names = [index for index, argument in enumerate(arguments) if argument == "--command-name"]


def result(order, index):
    mean = 0.001 * order
    seconds = {"unit": "second", "count": 1, "mean": mean, "stddev": 0.0, "median": mean,
               "min": mean, "max": mean}
    return {"command": arguments[index + 2], "name": arguments[index + 1],
            "measurements": [{"time_wall_clock": {"value": mean, "unit": "second"}}],
            "summary": {"time_wall_clock": seconds}}


with open(export, "w") as file:
    json.dump({"schema_version": 2, "primary_metric": "time_wall_clock",
               "results": [result(order, index) for order, index in enumerate(names, start=1)]},
              file)
)stand-in";

// Returns how many lines of a text begin with a start.
std::size_t lines_beginning(std::string_view text, std::string_view start) {
    return static_cast<std::size_t>(
        std::ranges::count_if(text | std::views::split('\n'), [start](auto line) {
            return std::string_view{line.begin(), line.end()}.starts_with(start);
        }));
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

TEST_CASE("the measurement script prints each program's MB/s, from hyperfine's mean time, beside "
          "its peak memory, for each shape") {
    const TemporaryDirectory directory;
    const std::filesystem::path build = directory.file("build");
    const std::filesystem::path stand_ins = directory.file("stand-ins");
    place_program(build / "mkatoms", transcribing_stand_in);
    place_program(build / "tests/mkatoms220/mkatoms220", transcribing_stand_in);
    place_program(build / "bench/stages_bench", "#!/bin/sh\n");
    place_program(build / "bench/generate_transcript", generating_stand_in);
    place_program(stand_ins / "hyperfine", hyperfine_stand_in);
    const std::string measured = "PATH=" + shell_quoted(stand_ins) + ":\"$PATH\" exec /bin/sh " +
                                 shell_quoted(MEASURE_SCRIPT) + " " + shell_quoted(build);
    const Run run = run_program("/bin/sh", "-c " + shell_quoted(measured), "/dev/null");
    CHECK(run.exit_status == 0);
    CHECK(lines_beginning(run.output, "mkatoms: 1.0 MB/s, ") == 4);
    CHECK(lines_beginning(run.output, "mkatoms 2.20: 0.5 MB/s, ") == 4);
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
