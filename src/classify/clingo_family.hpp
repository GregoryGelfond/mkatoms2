#ifndef MKATOMS_CLINGO_FAMILY_HPP
#define MKATOMS_CLINGO_FAMILY_HPP

#include "classification.hpp"
#include "event.hpp"

#include <cstdint>
#include <optional>
#include <string_view>

namespace mkatoms::clingo_family {

// The start of an answer header.
inline constexpr std::string_view answer_prefix = "Answer: ";

// The start of a cost line.
inline constexpr std::string_view cost_prefix = "Optimization: ";

// A classifier of the family, whose transcript's end gives no event.
struct EndGivesNoEvent {
    // Returns the event that the end of the transcript gives, which is none.
    [[nodiscard]] static std::optional<Event> finish() noexcept { return std::nullopt; }
};

// Returns the conclusion that a status word the family shares states, if the line is one.
[[nodiscard]] std::optional<Cue> shared_conclusion(std::string_view line);

// Returns the event that a cost's positional weights give, or refuses malformed weights.
[[nodiscard]] Classification reported_cost(std::string_view weights);

// Returns the number that text spells in decimal digits, if it spells one that fits in 64 bits.
[[nodiscard]] std::optional<std::uint64_t> decimal(std::string_view text);

// Whether a text begins with a version: digits, a dot and digits, as in 5.8.2.
[[nodiscard]] bool begins_with_version(std::string_view text) noexcept;

} // namespace mkatoms::clingo_family

#endif // MKATOMS_CLINGO_FAMILY_HPP
