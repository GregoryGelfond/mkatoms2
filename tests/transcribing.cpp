#include "transcribing.hpp"

#include "assembler.hpp"
#include "classify/solvers.hpp"
#include "streaming.hpp"
#include "transcribe.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

// The directory of the cases that no solver recorded.
constexpr std::string_view synthetic_cases = "synthetic";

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

} // namespace

Transcribed transcribed(std::string transcript, const mkatoms::Options &options,
                        std::size_t chunk_bytes) {
    ChunkedSource input{std::move(transcript), chunk_bytes};
    CollectingSink output;
    std::expected<mkatoms::Outcome, mkatoms::Failure> result =
        mkatoms::transcribe(input, output, options);
    return Transcribed{.output = output.bytes(), .result = std::move(result)};
}

std::string contents_of(const std::filesystem::path &path) {
    std::ifstream file{path, std::ios::binary};
    REQUIRE(file.is_open());
    return std::string(std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{});
}

std::filesystem::path recorded_file_path(std::string_view recorded_case, std::string_view name) {
    return std::filesystem::path{MKATOMS_TRANSCRIPTS_DIR} / recorded_case / name;
}

std::string recorded_file(std::string_view recorded_case, std::string_view name) {
    return contents_of(recorded_file_path(recorded_case, name));
}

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

bool holds_recognised_expectations(std::string_view recorded_case) {
    return std::filesystem::exists(recorded_file_path(recorded_case, "expected-status-recognised"));
}

std::optional<mkatoms::Solver> recorded_solver(std::string_view recorded_case) {
    const std::string_view directory = recorded_case.substr(0, recorded_case.find('/'));
    if (directory == synthetic_cases) {
        return std::nullopt;
    }
    const std::optional<mkatoms::Solver> solver = mkatoms::solver_named(directory);
    REQUIRE(solver.has_value());
    return solver;
}
