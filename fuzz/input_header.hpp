#ifndef MKATOMS_FUZZ_INPUT_HEADER_HPP
#define MKATOMS_FUZZ_INPUT_HEADER_HPP

#include "mkatoms/transcribe.hpp"

#include <cstddef>
#include <cstdint>

// The bytes before the transcript in a fuzzer's input: the options byte, then the read-size byte.
inline constexpr std::size_t header_bytes = 2;

// Returns the options that a byte selects: by its four low bits, the selection, the form, the
// wrapping and the marker; by its four high bits, the solver.
[[nodiscard]] mkatoms::Options options_selected_by(std::uint8_t byte);

// Returns the size of the reads that a byte selects: that many bytes, or a whole chunk for 0.
[[nodiscard]] std::size_t read_size_selected_by(std::uint8_t byte) noexcept;

#endif // MKATOMS_FUZZ_INPUT_HEADER_HPP
