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

// Returns a program that stands in for hyperfine: it exports, for each command it names, the
// result that a Python expression gives of the command's name, its command and its mean time, which
// is 0.001 s for the first command and 0.002 s for the second. Its timing gives hyperfine 2's
// summary of a time.
std::string hyperfine_stand_in(std::string_view result) {
    return R"stand-in(#!/usr/bin/env python3
import json
import sys

arguments = sys.argv[1:]
export = arguments[arguments.index("--export-json") + 1]
names = [index for index, argument in enumerate(arguments) if argument == "--command-name"]


def timing(mean):
    return {"unit": "second", "count": 1, "mean": mean, "stddev": 0.0, "median": mean,
            "min": mean, "max": mean}


def result(name, command, mean):
    return )stand-in" +
           std::string{result} + R"stand-in(


with open(export, "w") as file:
    results = [result(arguments[index + 1], arguments[index + 2], 0.001 * order)
               for order, index in enumerate(names, start=1)]
    json.dump({"schema_version": 2, "primary_metric": "time_wall_clock", "results": results},
              file)
)stand-in";
}

// The result of a command in hyperfine 2's export.
constexpr std::string_view hyperfine_2_result =
    R"({"command": command, "name": name,
            "measurements": [{"time_wall_clock": {"value": mean, "unit": "second"}}],
            "summary": {"time_wall_clock": timing(mean)}})";

// Runs the measurement script on a build directory of stand-in programs, with a stand-in for
// hyperfine.
Run run_on_stand_ins(const std::string &hyperfine) {
    const TemporaryDirectory directory;
    const std::filesystem::path build = directory.file("build");
    const std::filesystem::path stand_ins = directory.file("stand-ins");
    place_program(build / "mkatoms", transcribing_stand_in);
    place_program(build / "tests/mkatoms220/mkatoms220", transcribing_stand_in);
    place_program(build / "bench/stages_bench", "#!/bin/sh\n");
    place_program(build / "bench/generate_transcript", generating_stand_in);
    place_program(stand_ins / "hyperfine", hyperfine);
    const std::string measured = "PATH=" + shell_quoted(stand_ins) + ":\"$PATH\" exec /bin/sh " +
                                 shell_quoted(MEASURE_SCRIPT) + " " + shell_quoted(build);
    return run_program("/bin/sh", "-c " + shell_quoted(measured), "/dev/null");
}

// The shapes that the measurement script measures, each with the count it generates.
constexpr std::array<std::string_view, 4> shapes_measured{"many-small 1000000", "one-huge 1000000",
                                                          "strings 100000", "optimisation 100000"};

// Returns the lines of a text, each without its newline.
std::vector<std::string> lines_of(std::string_view text) {
    std::vector<std::string> lines =
        text | std::views::split('\n') |
        std::views::transform([](auto line) { return std::string{line.begin(), line.end()}; }) |
        std::ranges::to<std::vector>();
    if (!lines.empty() && lines.back().empty()) {
        lines.pop_back();
    }
    return lines;
}

// Whether a line states a program's throughput, as given, and a peak resident memory of some
// positive number of bytes.
bool states_measurement(std::string_view line, std::string_view program,
                        std::string_view throughput) {
    const std::string start = std::string{program} + ": " + std::string{throughput} + " MB/s, ";
    constexpr std::string_view end = " bytes of peak resident memory";
    if (!line.starts_with(start) || !line.ends_with(end) ||
        line.size() <= start.size() + end.size()) {
        return false;
    }
    const std::string_view bytes =
        line.substr(start.size(), line.size() - start.size() - end.size());
    return bytes.front() != '0' &&
           std::ranges::all_of(bytes, [](char each) { return each >= '0' && each <= '9'; });
}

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

TEST_CASE("the measurement script prints, for each shape, its size and each program's MB/s, from "
          "hyperfine's mean time, and peak memory") {
    const Run run = run_on_stand_ins(hyperfine_stand_in(hyperfine_2_result));
    CHECK(run.exit_status == 0);
    const std::vector<std::string> lines = lines_of(run.output);
    REQUIRE(lines.size() == 3 * shapes_measured.size());
    for (const auto [index, shape] : std::views::enumerate(shapes_measured)) {
        const auto first = static_cast<std::size_t>(3 * index);
        CAPTURE(shape);
        CHECK(lines.at(first) == std::string{shape} + ": 1000 bytes");
        CHECK(states_measurement(lines.at(first + 1), "mkatoms", "1.0"));
        CHECK(states_measurement(lines.at(first + 2), "mkatoms 2.20", "0.5"));
    }
}

TEST_CASE("the measurement script stops, with a diagnostic and no MB/s line, on an export of "
          "timings that gives it no positive mean time for a command") {
    const std::string_view result =
        GENERATE(as<std::string_view>{}, R"({"command": command, "mean": mean})",
                 R"({"command": command, "name": "another " + name,
                     "summary": {"time_wall_clock": timing(mean)}})",
                 R"({"command": command, "name": name,
                     "summary": {"time_wall_clock": timing(0.0)}})");
    CAPTURE(result);
    const Run run = run_on_stand_ins(hyperfine_stand_in(result));
    CHECK(run.exit_status == EXIT_FAILURE);
    CHECK(lines_beginning(run.output, "mkatoms: ") == 0);
    CHECK(run.diagnostics ==
          "hyperfine's export gives no positive mean time in seconds for mkatoms many-small\n");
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
