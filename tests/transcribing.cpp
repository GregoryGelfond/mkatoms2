#include "transcribing.hpp"

#include "mkatoms/io.hpp"
#include "mkatoms/transcribe.hpp"
#include "streaming.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <expected>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>

Transcribed transcribed(std::string transcript, const mkatoms::Options &options,
                        std::size_t chunk_bytes) {
    ChunkedSource input{std::move(transcript), chunk_bytes};
    CollectingSink output;
    std::expected<mkatoms::Report, mkatoms::Failure> result =
        mkatoms::transcribe(input, output, options);
    return Transcribed{output.bytes(), std::move(result)};
}

std::string recorded_file(std::string_view recorded_case, std::string_view name) {
    std::ifstream file{std::filesystem::path{MKATOMS_TRANSCRIPTS_DIR} / recorded_case / name,
                       std::ios::binary};
    REQUIRE(file.is_open());
    return std::string(std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{});
}
