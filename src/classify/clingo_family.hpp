#ifndef MKATOMS_CLINGO_FAMILY_HPP
#define MKATOMS_CLINGO_FAMILY_HPP

#include "classification.hpp"
#include "mkatoms/event.hpp"

#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <variant>

namespace mkatoms::clingo_family {

// The start of an answer header.
inline constexpr std::string_view answer_prefix = "Answer: ";

// The start of a cost line.
inline constexpr std::string_view cost_prefix = "Optimization: ";

// Returns the conclusion that a status word the family shares states, if the line is one.
[[nodiscard]] std::optional<Event> shared_conclusion(std::string_view line);

// Returns the event that a cost's positional weights give, or refuses malformed weights.
[[nodiscard]] Classification reported_cost(std::string_view weights);

// Returns the number that text spells in decimal digits, if it spells one that fits in 64 bits.
[[nodiscard]] std::optional<std::uint64_t> decimal(std::string_view text);

// Whether a text begins with a version: digits, a dot and digits, as in 5.8.2.
[[nodiscard]] bool begins_with_version(std::string_view text) noexcept;

// Returns a conclusion's event, if there is one, and moves stage into the postamble: to
// after_unknown for an unknown result, and otherwise to after_conclusion.
template <typename Stage>
[[nodiscard]] std::optional<Classification> enter_postamble(std::optional<Event> conclusion,
                                                            Stage &stage, Stage after_unknown,
                                                            Stage after_conclusion) {
    if (!conclusion) {
        return std::nullopt;
    }
    stage = std::holds_alternative<event::Unknown>(*conclusion) ? after_unknown : after_conclusion;
    return *std::move(conclusion);
}

} // namespace mkatoms::clingo_family

#endif // MKATOMS_CLINGO_FAMILY_HPP
