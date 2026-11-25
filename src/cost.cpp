#include "mkatoms/cost.hpp"

#include "mkatoms/refusal.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <memory>
#include <ranges>
#include <span>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace mkatoms {

namespace {

// The text between the fields of a cost: its weights, or its weights with their levels.
constexpr char field_separator = ' ';

// The text between a weight and its level.
constexpr char level_mark = '@';

// A weight and the level it is tagged with.
struct LevelledWeight {
    std::int64_t level;
    std::int64_t weight;
};

// Returns the 64-bit integer that text spells.
std::expected<std::int64_t, LineRefusalKind> integer(std::string_view text) {
    std::int64_t value{};
    const auto [end, error] =
        std::from_chars(std::to_address(text.begin()), std::to_address(text.end()), value);
    if (error == std::errc::invalid_argument || end != std::to_address(text.end())) {
        return std::unexpected(LineRefusalKind::malformed_cost);
    }
    if (error == std::errc::result_out_of_range) {
        return std::unexpected(LineRefusalKind::cost_out_of_range);
    }
    return value;
}

// Returns the weight and level that text spells as the weight, an at sign and the level.
std::expected<LevelledWeight, LineRefusalKind> levelled_weight(std::string_view text) {
    const std::size_t mark = text.find(level_mark);
    if (mark == std::string_view::npos) {
        return std::unexpected(LineRefusalKind::malformed_cost);
    }
    return integer(text | std::views::take(mark)).and_then([text, mark](std::int64_t weight) {
        return integer(text | std::views::drop(mark + 1)).transform([weight](std::int64_t level) {
            return LevelledWeight{.level = level, .weight = weight};
        });
    });
}

// Returns the fields of a cost's text, each read by read_field; a cost has at least one.
template <typename Field>
std::expected<std::vector<Field>, LineRefusalKind>
read_fields(std::string_view text,
            std::expected<Field, LineRefusalKind> (*read_field)(std::string_view)) {
    std::vector<Field> fields;
    for (const auto field_text : std::views::split(text, field_separator)) {
        const std::expected<Field, LineRefusalKind> field =
            read_field(std::string_view{field_text});
        if (!field) {
            return std::unexpected(field.error());
        }
        fields.push_back(*field);
    }
    if (fields.empty()) {
        return std::unexpected(LineRefusalKind::malformed_cost);
    }
    return fields;
}

// Returns levelled weights from the highest level down, refusing a level given twice.
std::expected<std::vector<LevelledWeight>, LineRefusalKind>
highest_level_first(std::vector<LevelledWeight> pairs) {
    std::ranges::sort(pairs, std::ranges::greater{}, &LevelledWeight::level);
    if (std::ranges::adjacent_find(pairs, {}, &LevelledWeight::level) != pairs.end()) {
        return std::unexpected(LineRefusalKind::malformed_cost);
    }
    return pairs;
}

} // namespace

Cost::Cost(std::vector<std::int64_t> weights, std::vector<std::int64_t> levels) noexcept
    : weights_{std::move(weights)}, levels_{std::move(levels)} {}

std::expected<Cost, LineRefusalKind> Cost::positional(std::string_view weights) {
    return read_fields(weights, integer).transform([](std::vector<std::int64_t> read) {
        return Cost{std::move(read), {}};
    });
}

std::expected<Cost, LineRefusalKind> Cost::levelled(std::string_view pairs) {
    return read_fields(pairs, levelled_weight)
        .and_then(highest_level_first)
        .transform([](const std::vector<LevelledWeight> &ordered) {
            return Cost{ordered | std::views::transform(&LevelledWeight::weight) |
                            std::ranges::to<std::vector>(),
                        ordered | std::views::transform(&LevelledWeight::level) |
                            std::ranges::to<std::vector>()};
        });
}

std::span<const std::int64_t> Cost::weights() const noexcept { return weights_; }

bool Cost::same_shape(const Cost &other) const noexcept {
    return levels_ == other.levels_ && weights_.size() == other.weights_.size();
}

} // namespace mkatoms
