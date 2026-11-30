#include "clingo_family.hpp"

#include "classification.hpp"
#include "cost.hpp"
#include "digits.hpp"
#include "event.hpp"

#include <cstdint>
#include <expected>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>

namespace mkatoms::clingo_family {

std::optional<Cue> shared_conclusion(std::string_view line) {
    if (line == "SATISFIABLE") {
        return Cue::satisfiable;
    }
    if (line == "UNSATISFIABLE") {
        return Cue::unsatisfiable;
    }
    if (line == "OPTIMUM FOUND") {
        return Cue::optimum_proven;
    }
    return std::nullopt;
}

Classification reported_cost(std::string_view weights) {
    return Cost::positional(weights).transform(
        [](Cost cost) -> Event { return event::CostReported{std::move(cost)}; });
}

std::optional<std::uint64_t> decimal(std::string_view text) {
    const std::expected<std::uint64_t, std::errc> number = integer_spelled_by<std::uint64_t>(text);
    if (!number) {
        return std::nullopt;
    }
    return *number;
}

} // namespace mkatoms::clingo_family
