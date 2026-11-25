#ifndef MKATOMS_TESTS_TRANSCRIBING_HPP
#define MKATOMS_TESTS_TRANSCRIBING_HPP

#include "mkatoms/io.hpp"
#include "mkatoms/transcribe.hpp"

#include <cstddef>
#include <expected>
#include <filesystem>
#include <string>
#include <string_view>

// What transcribing a transcript gave: the bytes it wrote, and its report or the failure.
struct Transcribed {
    std::string output;
    std::expected<mkatoms::Report, mkatoms::Failure> result;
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

#endif // MKATOMS_TESTS_TRANSCRIBING_HPP
