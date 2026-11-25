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
#include <vector>

namespace {

// How many rounds of runs time the transcripts; the shortest time of each counts.
constexpr std::size_t timed_rounds = 3;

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

// The times to transcribe a transcript of size N and one of size 2N.
struct Times {
    std::chrono::steady_clock::duration for_n;
    std::chrono::steady_clock::duration for_2n;
};

// Returns the shortest times of timed_rounds rounds, each of which transcribes the N transcript and
// then the 2N transcript, so that a change in load reaches both alike.
Times shortest_times(const std::string &n_transcript, const std::string &twice_n_transcript) {
    const std::vector<Times> rounds =
        std::views::iota(std::size_t{0}, timed_rounds) |
        std::views::transform([&](std::size_t /*round*/) {
            return Times{time_to_transcribe(n_transcript), time_to_transcribe(twice_n_transcript)};
        }) |
        std::ranges::to<std::vector>();
    return Times{std::ranges::min(rounds | std::views::transform(&Times::for_n)),
                 std::ranges::min(rounds | std::views::transform(&Times::for_2n))};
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
    const Times shortest =
        shortest_times(generated_transcript(*shape, n), generated_transcript(*shape, 2 * n));
    CHECK(shortest.for_2n < growth_bound * shortest.for_n);
}
