#include "mkatoms/assembler.hpp"
#include "mkatoms/io.hpp"
#include "mkatoms/solver.hpp"
#include "mkatoms/transcribe.hpp"
#include "mkatoms/view.hpp"
#include "streaming.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <span>
#include <string>

namespace {

using mkatoms::Form;
using mkatoms::Marker;
using mkatoms::Selection;
using mkatoms::Solver;
using mkatoms::Wrapping;

// The solvers that an options byte names by their number; any other number selects recognition.
constexpr std::array named_solvers{Solver::clingo, Solver::clingcon, Solver::zetesis, Solver::dlv,
                                   Solver::wasp};

// The bits of an options byte that select the selection, the form, the wrapping and the marker.
constexpr unsigned selection_bit = 0;
constexpr unsigned form_bit = 1;
constexpr unsigned wrapping_bit = 2;
constexpr unsigned marker_bit = 3;

// The lowest bit of the number of the solver that an options byte names.
constexpr unsigned solver_shift = 4;

// The bytes before the transcript: the options byte, then the read-size byte.
constexpr std::size_t header_bytes = 2;

// Whether a bit of a byte is set.
bool is_set(std::uint8_t byte, unsigned bit) noexcept {
    return ((static_cast<unsigned>(byte) >> bit) & 1U) != 0U;
}

// Returns the solver that an options byte names, or none for recognition.
std::optional<Solver> solver_named_by(std::uint8_t byte) {
    const std::size_t number = static_cast<unsigned>(byte) >> solver_shift;
    if (number >= named_solvers.size()) {
        return std::nullopt;
    }
    return named_solvers.at(number);
}

// Returns the options that a byte selects: by its four low bits, the selection, the form, the
// wrapping and the marker; by its four high bits, the solver.
mkatoms::Options options_selected_by(std::uint8_t byte) {
    return mkatoms::Options{
        .solver = solver_named_by(byte),
        .selection = is_set(byte, selection_bit) ? Selection::every_reported : Selection::optimal,
        .view = {.form = is_set(byte, form_bit) ? Form::facts : Form::plain,
                 .wrapping = is_set(byte, wrapping_bit) ? Wrapping::meta_model : Wrapping::none,
                 .marker = is_set(byte, marker_bit) ? Marker::omitted : Marker::written},
    };
}

// Returns the size of the reads that a byte selects: that many bytes, or a whole chunk for 0.
std::size_t read_size_selected_by(std::uint8_t byte) noexcept {
    return byte == 0 ? mkatoms::io_chunk_bytes : byte;
}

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

// Transcribes the bytes after the first two with the options that the first selects, reading them
// in reads of the size that the second selects.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size);

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size) {
    const std::span<const std::uint8_t> input = input_of(data, size);
    if (input.size() < header_bytes) {
        return 0;
    }
    const std::uint8_t options_byte = input[0];
    const std::uint8_t read_size_byte = input[1];
    ChunkedSource transcript{transcript_of(input.subspan(header_bytes)),
                             read_size_selected_by(read_size_byte)};
    DiscardingSink output;
    static_cast<void>(mkatoms::transcribe(transcript, output, options_selected_by(options_byte)));
    return 0;
}
