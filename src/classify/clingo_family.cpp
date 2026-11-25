#include "clingo_family.hpp"

#include "mkatoms/cost.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>

namespace mkatoms::clingo_family {

namespace {

// The digits of a version's numbers.
constexpr std::string_view digits = "0123456789";

// Returns the length of the digits a text begins with.
std::size_t leading_digits(std::string_view text) noexcept {
    return std::min(text.find_first_not_of(digits), text.size());
}

} // namespace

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

std::expected<Event, RefusalKind> reported_cost(std::string_view weights) {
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
    const std::size_t major = leading_digits(text);
    return major != 0 && text.substr(major).starts_with('.') &&
           leading_digits(text.substr(major + 1)) != 0;
}

} // namespace mkatoms::clingo_family
