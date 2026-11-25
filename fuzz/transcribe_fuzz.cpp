#include "input_header.hpp"
#include "mkatoms/transcribe.hpp"
#include "streaming.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <ranges>
#include <span>
#include <string>

namespace {

#pragma clang diagnostic push
// libFuzzer passes its input as a pointer and a size.
#pragma clang diagnostic ignored "-Wunsafe-buffer-usage-in-container"

// Returns the input that libFuzzer passes.
std::span<const std::uint8_t> input_of(const std::uint8_t *data, std::size_t size) noexcept {
    return {data, size};
}

#pragma clang diagnostic pop

// Returns the bytes of an input as the text of a transcript.
std::string transcript_of(std::span<const std::uint8_t> input) {
    return input |
           std::views::transform([](std::uint8_t byte) { return static_cast<char>(byte); }) |
           std::ranges::to<std::string>();
}

} // namespace

// Transcribes the bytes after the input header with the options that its options byte selects, in
// reads of the size that its read-size byte selects.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size);

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size) {
    const std::span<const std::uint8_t> input = input_of(data, size);
    if (input.size() < input_header_bytes) {
        return 0;
    }
    std::array<std::uint8_t, input_header_bytes> input_header{};
    std::ranges::copy(input.first<input_header_bytes>(), input_header.begin());
    const auto [options_byte, read_size_byte] = input_header;
    ChunkedSource transcript{transcript_of(input.subspan(input_header_bytes)),
                             read_size_selected_by(read_size_byte)};
    DiscardingSink output;
    static_cast<void>(mkatoms::transcribe(transcript, output, options_selected_by(options_byte)));
    return 0;
}
