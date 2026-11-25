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
