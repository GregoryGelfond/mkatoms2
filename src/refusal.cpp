#include "mkatoms/refusal.hpp"

#include <cstddef>
#include <iterator>
#include <ranges>
#include <string_view>
#include <utility>

namespace mkatoms {

namespace {

// The top two bits of a byte, which mark a byte that continues a UTF-8 character.
constexpr unsigned int top_two_bits = 0b1100'0000U;

// The mark of a byte that continues a UTF-8 character: 10 in its top two bits.
constexpr unsigned int continuation_mark = 0b1000'0000U;

// Whether a byte continues a UTF-8 character, rather than beginning one.
bool continues_character(char byte) noexcept {
    return (static_cast<unsigned char>(byte) & top_two_bits) == continuation_mark;
}

} // namespace

RefusalKind refusal_kind(LineRefusalKind kind) noexcept {
    switch (kind) {
    case LineRefusalKind::unrecognised_input:
        return RefusalKind::unrecognised_input;
    case LineRefusalKind::contradicting_banner:
        return RefusalKind::contradicting_banner;
    case LineRefusalKind::unrecognised_line:
        return RefusalKind::unrecognised_line;
    case LineRefusalKind::malformed_entry:
        return RefusalKind::malformed_entry;
    case LineRefusalKind::malformed_assignment:
        return RefusalKind::malformed_assignment;
    case LineRefusalKind::malformed_cost:
        return RefusalKind::malformed_cost;
    case LineRefusalKind::cost_out_of_range:
        return RefusalKind::cost_out_of_range;
    case LineRefusalKind::cost_shape_changed:
        return RefusalKind::cost_shape_changed;
    case LineRefusalKind::cost_worsened:
        return RefusalKind::cost_worsened;
    case LineRefusalKind::better_after_settled:
        return RefusalKind::better_after_settled;
    case LineRefusalKind::unsupported_mode:
        return RefusalKind::unsupported_mode;
    }
    std::unreachable();
}

std::string_view describe(RefusalKind kind) noexcept {
    switch (kind) {
    case RefusalKind::unrecognised_input:
        return "not the output of a supported solver";
    case RefusalKind::contradicting_banner:
        return "another solver's banner contradicts the named solver";
    case RefusalKind::unrecognised_line:
        return "unrecognised line";
    case RefusalKind::malformed_entry:
        return "malformed entry";
    case RefusalKind::malformed_assignment:
        return "malformed assignment";
    case RefusalKind::malformed_cost:
        return "malformed cost";
    case RefusalKind::cost_out_of_range:
        return "cost out of range";
    case RefusalKind::cost_shape_changed:
        return "cost with different priorities from earlier costs";
    case RefusalKind::cost_worsened:
        return "cost worse than the best so far";
    case RefusalKind::better_after_settled:
        return "better cost after settled answer sets were written";
    case RefusalKind::unsupported_mode:
        return "unsupported solver mode";
    case RefusalKind::shown_term_as_fact:
        return "shown term cannot be written as a fact";
    }
    std::unreachable();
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
