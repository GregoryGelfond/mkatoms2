#include "mkatoms/refusal.hpp"

#include <cstddef>
#include <string_view>
#include <utility>

namespace mkatoms {

namespace {

// Whether a byte continues a UTF-8 character, rather than beginning one.
bool continues_character(char byte) noexcept {
    return (static_cast<unsigned char>(byte) & 0b1100'0000U) == 0b1000'0000U;
}

} // namespace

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
    std::size_t end = excerpt_bytes;
    while (end > 0 && continues_character(text[end])) {
        --end;
    }
    return text.substr(0, end);
}

} // namespace mkatoms
