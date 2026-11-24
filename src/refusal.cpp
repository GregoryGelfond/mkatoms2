#include "mkatoms/refusal.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <ranges>
#include <string_view>
#include <utility>

namespace mkatoms {

namespace {

// A refusal kind and the phrase that describes it.
struct Description {
    RefusalKind kind;
    std::string_view phrase;
};

// The description of every refusal kind, each at the position of its kind.
constexpr std::array descriptions{
    Description{RefusalKind::unrecognised_input, "not the output of a supported solver"},
    Description{RefusalKind::unrecognised_line, "unrecognised line"},
    Description{RefusalKind::malformed_entry, "malformed entry"},
    Description{RefusalKind::malformed_assignment, "malformed assignment"},
    Description{RefusalKind::malformed_cost, "malformed cost"},
    Description{RefusalKind::cost_out_of_range, "cost weight out of range"},
    Description{RefusalKind::cost_shape_changed, "cost with a different number of priorities"},
    Description{RefusalKind::cost_worsened, "cost worse than the best so far"},
    Description{RefusalKind::better_after_tie, "better cost after tied optima were written"},
    Description{RefusalKind::unsupported_mode, "unsupported solver mode"},
    Description{RefusalKind::shown_term_as_fact, "shown term cannot be written as a fact"},
};

static_assert(std::ranges::all_of(std::views::iota(std::size_t{0}, descriptions.size()),
                                  [](std::size_t position) {
                                      return std::size_t{std::to_underlying(
                                                 descriptions[position].kind)} == position;
                                  }),
              "each description sits at the position of its kind");

} // namespace

std::string_view describe(RefusalKind kind) noexcept {
    return descriptions[std::to_underlying(kind)].phrase;
}

} // namespace mkatoms
