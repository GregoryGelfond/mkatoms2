#ifndef MKATOMS_TESTS_TRANSCRIBING_HPP
#define MKATOMS_TESTS_TRANSCRIBING_HPP

#include "mkatoms/transcribe.hpp"

#include <expected>
#include <string>
#include <string_view>

// What transcribing a transcript gave: the bytes it wrote, and its report or the failure.
struct Transcribed {
    std::string output;
    std::expected<mkatoms::Report, mkatoms::Failure> result;
};

// Transcribes a transcript under options, served a chunk at a time.
Transcribed transcribed(std::string transcript, const mkatoms::Options &options = {});

// Returns the bytes of a file of a recorded case, such as clingo/opt and output.txt.
std::string recorded_file(std::string_view recorded_case, std::string_view name);

#endif // MKATOMS_TESTS_TRANSCRIBING_HPP
