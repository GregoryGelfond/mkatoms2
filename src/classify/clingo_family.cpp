#include "clingo_family.hpp"

#include "digits.hpp"
#include "mkatoms/cost.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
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

std::expected<Event, LineRefusalKind> reported_cost(std::string_view weights) {
    return Cost::positional(weights).transform(
        [](Cost cost) -> Event { return event::CostReported{std::move(cost)}; });
}

std::optional<std::uint64_t> decimal(std::string_view text) {
    std::uint64_t value{};
    const auto [end, error] =
        std::from_chars(std::to_address(text.begin()), std::to_address(text.end()), value);
    if (error != std::errc{} || end != std::to_address(text.end())) {
        return std::nullopt;
    }
    return value;
}

bool begins_with_version(std::string_view text) noexcept {
    const std::size_t major_length = leading_digit_count(text);
    return major_length != 0 && (text | std::views::drop(major_length)).starts_with('.') &&
           leading_digit_count(text | std::views::drop(major_length + 1)) != 0;
}

} // namespace mkatoms::clingo_family
