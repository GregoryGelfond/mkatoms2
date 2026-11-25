#include "mkatoms/refusal.hpp"

#include <string_view>
#include <utility>

namespace mkatoms {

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

} // namespace mkatoms
