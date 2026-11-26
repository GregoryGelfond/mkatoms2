#include "mkatoms/refusal.hpp"

#include "overloaded.hpp"
#include "utf8.hpp"

#include <cstddef>
#include <iterator>
#include <ranges>
#include <string_view>
#include <utility>
#include <variant>

namespace mkatoms {

namespace {

// Returns the phrase that describes a kind of line that mkatoms refuses to read.
std::string_view line_refusal_description(LineRefusalKind kind) noexcept {
    switch (kind) {
    case LineRefusalKind::unrecognised_input:
        return "not the output of a supported solver";
    case LineRefusalKind::contradicting_banner:
        return "another solver's banner contradicts the named solver";
    case LineRefusalKind::unrecognised_line:
        return "unrecognised line";
    case LineRefusalKind::malformed_entry:
        return "malformed entry";
    case LineRefusalKind::malformed_assignment:
        return "malformed assignment";
    case LineRefusalKind::malformed_cost:
        return "malformed cost";
    case LineRefusalKind::cost_out_of_range:
        return "cost out of range";
    case LineRefusalKind::cost_shape_changed:
        return "cost with different priorities from earlier costs";
    case LineRefusalKind::cost_worsened:
        return "cost worse than the best so far";
    case LineRefusalKind::better_after_settled:
        return "better cost after settled answer sets were written";
    case LineRefusalKind::unsupported_mode:
        return "unsupported solver mode";
    }
    std::unreachable();
}

} // namespace

// NOLINTNEXTLINE(bugprone-exception-escape): kind is never valueless, so std::visit cannot throw
std::string_view describe(const RefusalKind &kind) noexcept {
    return std::visit(
        Overloaded{[](LineRefusalKind line_kind) { return line_refusal_description(line_kind); },
                   [](const ShownTermAsFact & /*shown_term*/) -> std::string_view {
                       return "shown term cannot be written as a fact";
                   }},
        kind);
}

std::string_view excerpt_of(std::string_view text) noexcept {
    if (text.size() <= excerpt_bytes) {
        return text;
    }
    const auto continuation_at_cut = text | std::views::take(excerpt_bytes + 1) |
                                     std::views::drop(1) | std::views::reverse |
                                     std::views::take_while(continues_character);
    return text | std::views::take(excerpt_bytes - static_cast<std::size_t>(
                                                       std::ranges::distance(continuation_at_cut)));
}

} // namespace mkatoms
