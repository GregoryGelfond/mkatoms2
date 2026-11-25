#ifndef MKATOMS_BENCH_TRANSCRIPT_SHAPES_HPP
#define MKATOMS_BENCH_TRANSCRIPT_SHAPES_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

// The shapes of the generated clingo transcripts that measure mkatoms: many answer sets of five
// atoms, one answer set of many atoms, answer sets of long, escape-heavy strings, and the improving
// answer sets of an optimisation.
enum class TranscriptShape : std::uint8_t { many_small, one_huge, strings, optimisation };

// Returns the transcript shape that a name names, such as many-small, if it names one.
[[nodiscard]] std::optional<TranscriptShape> transcript_shape_named(std::string_view name);

// Returns the entry line of an answer set of a number of atoms, p(1) onwards, without its newline.
[[nodiscard]] std::string generated_entry_line(std::size_t atoms);

// Returns a clingo transcript of a shape: count answer sets, or one answer set of count atoms, for
// a positive count.
[[nodiscard]] std::string generated_transcript(TranscriptShape shape, std::size_t count);

#endif // MKATOMS_BENCH_TRANSCRIPT_SHAPES_HPP
