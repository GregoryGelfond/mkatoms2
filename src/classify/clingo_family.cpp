#include "clingo_family.hpp"

#include "classification.hpp"
#include "digits.hpp"
#include "mkatoms/cost.hpp"
#include "mkatoms/event.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <ranges>
#include <string_view>
#include <system_error>
#include <utility>

namespace mkatoms::clingo_family {

std::optional<Event> shared_conclusion(std::string_view line) {
    if (line == "SATISFIABLE") {
        return event::Satisfiable{};
    }
    if (line == "UNSATISFIABLE") {
        return event::Unsatisfiable{};
    }
    if (line == "OPTIMUM FOUND") {
        return event::OptimumProven{};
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

bool begins_with_version(std::string_view text) noexcept {
    const std::size_t major_length = leading_digit_count(text);
    return major_length != 0 && (text | std::views::drop(major_length)).starts_with('.') &&
           leading_digit_count(text | std::views::drop(major_length + 1)) != 0;
}

} // namespace mkatoms::clingo_family
