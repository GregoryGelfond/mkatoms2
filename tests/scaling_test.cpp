#include "assembler.hpp"
#include "io.hpp"
#include "streaming.hpp"
#include "transcribe.hpp"
#include "transcript_shapes.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <ctime>
#include <expected>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

namespace {

// How many rounds of runs time the transcripts; the shortest time of each counts.
constexpr std::size_t timed_rounds = 3;

// The most that doubling a transcript may multiply the processor time to transcribe it.
constexpr double growth_bound = 3.0;

// A processor time, in seconds.
using ProcessorTime = std::chrono::duration<double>;

// Returns the processor time that transcribing a transcript once takes.
ProcessorTime processor_time_to_transcribe(const std::string &transcript) {
    ChunkedSource input{transcript, mkatoms::io_chunk_bytes};
    DiscardingSink output;
    const std::clock_t start = std::clock();
    const std::expected<mkatoms::Outcome, mkatoms::Failure> transcribed =
        mkatoms::transcribe(input, output, {});
    const std::clock_t end = std::clock();
    REQUIRE(transcribed.has_value());
    return ProcessorTime{static_cast<double>(end - start) / static_cast<double>(CLOCKS_PER_SEC)};
}

// The processor times to transcribe a transcript of size N and one of size 2N.
struct Times {
    ProcessorTime for_n;
    ProcessorTime for_2n;
};

// Returns the shortest times of timed_rounds rounds, each of which transcribes the N transcript and
// then the 2N transcript.
Times shortest_times(const std::string &n_transcript, const std::string &twice_n_transcript) {
    const std::vector<Times> rounds =
        std::views::iota(std::size_t{0}, timed_rounds) |
        std::views::transform([&](std::size_t /*round*/) {
            return Times{.for_n = processor_time_to_transcribe(n_transcript),
                         .for_2n = processor_time_to_transcribe(twice_n_transcript)};
        }) |
        std::ranges::to<std::vector>();
    return Times{.for_n = std::ranges::min(rounds | std::views::transform(&Times::for_n)),
                 .for_2n = std::ranges::min(rounds | std::views::transform(&Times::for_2n))};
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
    const Times shortest = shortest_times(generated_transcript(shape.value(), n),
                                          generated_transcript(shape.value(), 2 * n));
    CHECK(shortest.for_2n / shortest.for_n < growth_bound);
}
