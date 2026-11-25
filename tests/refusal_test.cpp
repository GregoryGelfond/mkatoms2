#include "mkatoms/refusal.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <string_view>

using mkatoms::RefusalKind;

TEST_CASE("each refusal kind is described by its own phrase") {
    const auto [kind, phrase] = GENERATE(table<RefusalKind, std::string_view>({
        {RefusalKind::unrecognised_input, "not the output of a supported solver"},
        {RefusalKind::contradicting_banner, "another solver's banner contradicts the named solver"},
        {RefusalKind::unrecognised_line, "unrecognised line"},
        {RefusalKind::malformed_entry, "malformed entry"},
        {RefusalKind::malformed_assignment, "malformed assignment"},
        {RefusalKind::malformed_cost, "malformed cost"},
        {RefusalKind::cost_out_of_range, "cost out of range"},
        {RefusalKind::cost_shape_changed, "cost with different priorities from earlier costs"},
        {RefusalKind::cost_worsened, "cost worse than the best so far"},
        {RefusalKind::better_after_settled, "better cost after settled answer sets were written"},
        {RefusalKind::unsupported_mode, "unsupported solver mode"},
        {RefusalKind::shown_term_as_fact, "shown term cannot be written as a fact"},
    }));
    CHECK(mkatoms::describe(kind) == phrase);
}
