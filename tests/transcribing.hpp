#ifndef MKATOMS_TESTS_TRANSCRIBING_HPP
#define MKATOMS_TESTS_TRANSCRIBING_HPP

#include "assembler.hpp"
#include "classify/solvers.hpp"
#include "io.hpp"
#include "transcribe.hpp"

#include <cstddef>
#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// What transcribing a transcript gave: the bytes it wrote, and its outcome or the failure.
struct Transcribed {
    std::string output;
    std::expected<mkatoms::Outcome, mkatoms::Failure> result;
};

// Transcribes a transcript under options, served in reads of at most chunk_bytes.
Transcribed transcribed(std::string transcript, const mkatoms::Options &options = {},
                        std::size_t chunk_bytes = mkatoms::io_chunk_bytes);

// Returns the bytes of a file.
std::string contents_of(const std::filesystem::path &path);

// Returns the path of a file of a recorded case, such as clingo/opt and output.txt.
std::filesystem::path recorded_file_path(std::string_view recorded_case, std::string_view name);

// Returns the bytes of a file of a recorded case, such as clingo/opt and output.txt.
std::string recorded_file(std::string_view recorded_case, std::string_view name);

// Returns every recorded case, such as clingo/opt, in order.
std::vector<std::string> recorded_cases();

// Returns the solver a case was recorded from, which only a synthetic case has none of.
std::optional<mkatoms::Solver> recorded_solver(std::string_view recorded_case);

// Whether a recorded case holds the expectations of its reading by recognition, which it holds
// only where that reading differs from its reading with its solver named.
bool holds_recognised_expectations(std::string_view recorded_case);

#endif // MKATOMS_TESTS_TRANSCRIBING_HPP
