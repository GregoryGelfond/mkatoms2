#include "mkatoms/io.hpp"
#include "mkatoms/transcribe.hpp"
#include "streaming.hpp"
#include "transcript_shapes.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <expected>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>

namespace {

// How many times a transcript is transcribed to time it; the shortest time counts.
constexpr std::size_t timed_runs = 3;

// The most that doubling a transcript may multiply the time to transcribe it.
constexpr double growth_bound = 3.0;

// Returns the time to transcribe a transcript once.
std::chrono::steady_clock::duration time_to_transcribe(const std::string &transcript) {
    ChunkedSource input{transcript, mkatoms::io_chunk_bytes};
    DiscardingSink output;
    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    const std::expected<mkatoms::Report, mkatoms::Failure> transcribed =
        mkatoms::transcribe(input, output, {});
    const std::chrono::steady_clock::duration time = std::chrono::steady_clock::now() - start;
    REQUIRE(transcribed.has_value());
    return time;
}

// Returns the shortest of the times to transcribe a transcript in timed_runs runs.
std::chrono::steady_clock::duration shortest_time_to_transcribe(const std::string &transcript) {
    return std::ranges::min(std::views::iota(std::size_t{0}, timed_runs) |
                            std::views::transform([&transcript](std::size_t /*run*/) {
                                return time_to_transcribe(transcript);
                            }));
}

} // namespace

TEST_CASE("transcription time grows linearly", "[scaling]") {
    const auto [shape_name, n] = GENERATE(table<std::string_view, std::size_t>({
        {"many-small", 200'000},
        {"one-huge", 500'000},
    }));
    CAPTURE(shape_name, n);
    const std::optional<TranscriptShape> shape = transcript_shape_named(shape_name);
    REQUIRE(shape.has_value());
    const std::chrono::steady_clock::duration time_for_n =
        shortest_time_to_transcribe(generated_transcript(*shape, n));
    const std::chrono::steady_clock::duration time_for_2n =
        shortest_time_to_transcribe(generated_transcript(*shape, 2 * n));
    CHECK(time_for_2n < growth_bound * time_for_n);
}
