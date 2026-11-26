#include "mkatoms/refusal.hpp"

#include "printing.hpp" // IWYU pragma: keep

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <cstddef>
#include <string>
#include <string_view>

namespace {

using mkatoms::excerpt_bytes;
using mkatoms::LineRefusalKind;
using mkatoms::RefusalKind;
using mkatoms::ShownTermAsFact;

// Characters of two, three and four bytes in UTF-8: é, € and an emoji.
constexpr std::string_view two_byte_character = "\xC3\xA9";
constexpr std::string_view three_byte_character = "\xE2\x82\xAC";
constexpr std::string_view four_byte_character = "\xF0\x9F\x98\x80";

} // namespace

TEST_CASE("each refusal kind is described by its own phrase") {
    const auto [kind, phrase] = GENERATE(table<RefusalKind, std::string_view>({
        {LineRefusalKind::unrecognised_input, "not the output of a supported solver"},
        {LineRefusalKind::contradicting_banner,
         "another solver's banner contradicts the named solver"},
        {LineRefusalKind::unrecognised_line, "unrecognised line"},
        {LineRefusalKind::malformed_entry, "malformed entry"},
        {LineRefusalKind::malformed_assignment, "malformed assignment"},
        {LineRefusalKind::malformed_cost, "malformed cost"},
        {LineRefusalKind::cost_out_of_range, "cost out of range"},
        {LineRefusalKind::cost_shape_changed, "cost with different priorities from earlier costs"},
        {LineRefusalKind::cost_worsened, "cost worse than the best so far"},
        {LineRefusalKind::better_after_settled,
         "better cost after settled answer sets were written"},
        {LineRefusalKind::unsupported_mode, "unsupported solver mode"},
        {ShownTermAsFact{}, "shown term cannot be written as a fact"},
    }));
    CHECK(mkatoms::describe(kind) == phrase);
}

TEST_CASE("an excerpt holds the whole of a text of at most 80 bytes") {
    const std::string_view last_character = GENERATE(std::string_view{"x"}, two_byte_character,
                                                     three_byte_character, four_byte_character);
    CAPTURE(last_character.size());
    const std::string text =
        std::string(excerpt_bytes - last_character.size(), 'x') + std::string{last_character};
    CHECK(mkatoms::excerpt_of(text) == text);
}

TEST_CASE("an excerpt of a longer ASCII text holds its first 80 bytes") {
    CHECK(mkatoms::excerpt_of(std::string(excerpt_bytes + 1, 'x')) ==
          std::string(excerpt_bytes, 'x'));
}

TEST_CASE("an excerpt never ends inside a UTF-8 character") {
    const std::string_view character =
        GENERATE(two_byte_character, three_byte_character, four_byte_character);
    const std::size_t bytes_before_cut = GENERATE_COPY(range(std::size_t{1}, character.size()));
    CAPTURE(character.size(), bytes_before_cut);
    const std::string before(excerpt_bytes - bytes_before_cut, 'x');
    CHECK(mkatoms::excerpt_of(before + std::string{character} + "y") == before);
}

TEST_CASE("an excerpt keeps a character that its last byte ends") {
    const std::string_view character =
        GENERATE(two_byte_character, three_byte_character, four_byte_character);
    CAPTURE(character.size());
    const std::string kept =
        std::string(excerpt_bytes - character.size(), 'x') + std::string{character};
    CHECK(mkatoms::excerpt_of(kept + "y") == kept);
}
