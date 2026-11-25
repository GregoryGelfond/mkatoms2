#include "brace_lines.hpp"

#include "digits.hpp"
#include "mkatoms/cost.hpp"
#include "mkatoms/entry.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <ranges>
#include <string_view>
#include <utility>

namespace mkatoms {

namespace {

// The braces around an entry line.
constexpr char opening_brace = '{';
constexpr char closing_brace = '}';

// The start of a cost line, whose weights are tagged with their levels.
constexpr std::string_view cost_prefix = "COST ";

// The starts of the lines reporting the bounds of the optimum.
constexpr std::string_view lower_bound_prefix = "COST LB: ";
constexpr std::string_view upper_bound_prefix = "COST UB: ";

// The status words that conclude a run.
constexpr std::string_view optimum_word = "OPTIMUM";
constexpr std::string_view incoherent_word = "INCOHERENT";

// Returns the entry line that a brace line holds between its braces, if the line is one.
std::optional<event::Entries> entries_of(std::string_view line) {
    if (!is_brace_line(line)) {
        return std::nullopt;
    }
    return event::Entries{.line = line | std::views::drop(1) | std::views::take(line.size() - 2),
                          .separator = Separator::comma_space};
}

// Whether a line reports a bound of the optimum.
bool is_bound(std::string_view line) {
    return line.starts_with(lower_bound_prefix) || line.starts_with(upper_bound_prefix);
}

// Returns the event that a cost's levelled weights give, or refuses malformed weights.
std::expected<Event, LineRefusalKind> reported_cost(std::string_view pairs) {
    return Cost::levelled(pairs).transform(
        [](Cost cost) -> Event { return event::CostReported{std::move(cost)}; });
}

} // namespace

bool is_brace_banner(std::string_view line, std::string_view banner_prefix) noexcept {
    if (!line.starts_with(banner_prefix)) {
        return false;
    }
    const std::string_view version = line | std::views::drop(banner_prefix.size());
    const std::size_t major_length = leading_digit_count(version);
    return major_length != 0 && (version | std::views::drop(major_length)).starts_with('.');
}

bool is_brace_line(std::string_view line) noexcept {
    return line.starts_with(opening_brace) && line.ends_with(closing_brace);
}

std::expected<Event, LineRefusalKind> BraceLines::classify(std::string_view line) {
    switch (stage_) {
    case Stage::preamble:
        return preamble_line(line);
    case Stage::searching:
        return searching_line(line);
    case Stage::listing:
        return listing_line(line);
    case Stage::concluded:
        return concluded_line(line);
    }
    std::unreachable();
}

std::optional<Event> BraceLines::finish() const noexcept {
    if (stage_ != Stage::listing) {
        return std::nullopt;
    }
    return event::Satisfiable{};
}

std::expected<Event, LineRefusalKind> BraceLines::preamble_line(std::string_view line) {
    return listed_event(line).value_or(event::Preamble{});
}

std::expected<Event, LineRefusalKind> BraceLines::searching_line(std::string_view line) {
    return listed_event(line).value_or(std::unexpected(LineRefusalKind::unrecognised_line));
}

std::optional<std::expected<Event, LineRefusalKind>>
BraceLines::listed_event(std::string_view line) {
    if (const std::optional<event::Entries> entries = entries_of(line)) {
        stage_ = Stage::listing;
        return *entries;
    }
    if (is_bound(line)) {
        stage_ = Stage::searching;
        return event::Ignorable{};
    }
    if (line.starts_with(opening_brace) || line.starts_with(cost_prefix)) {
        return std::unexpected(LineRefusalKind::unrecognised_line);
    }
    if (line == optimum_word) {
        stage_ = Stage::concluded;
        return event::OptimumProven{};
    }
    if (line == incoherent_word) {
        stage_ = Stage::concluded;
        return event::Unsatisfiable{};
    }
    return std::nullopt;
}

std::expected<Event, LineRefusalKind> BraceLines::listing_line(std::string_view line) {
    if (const std::optional<event::Entries> entries = entries_of(line)) {
        return *entries;
    }
    if (is_bound(line)) {
        return event::Ignorable{};
    }
    if (line.starts_with(cost_prefix)) {
        return reported_cost(line | std::views::drop(cost_prefix.size()));
    }
    if (line == optimum_word) {
        stage_ = Stage::concluded;
        return event::OptimumProven{};
    }
    return std::unexpected(LineRefusalKind::unrecognised_line);
}

std::expected<Event, LineRefusalKind> BraceLines::concluded_line(std::string_view line) {
    const bool continues_output = line.starts_with(cost_prefix) || is_brace_line(line) ||
                                  line == optimum_word || line == incoherent_word;
    if (continues_output) {
        return std::unexpected(LineRefusalKind::unsupported_mode);
    }
    return std::unexpected(LineRefusalKind::unrecognised_line);
}

} // namespace mkatoms
