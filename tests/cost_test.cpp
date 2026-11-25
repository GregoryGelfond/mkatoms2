#include "mkatoms/cost.hpp"

#include "mkatoms/refusal.hpp"
#include "printing.hpp" // IWYU pragma: keep

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <compare>
#include <cstdint>
#include <expected>
#include <limits>
#include <ranges>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using mkatoms::Cost;
using mkatoms::LineRefusalKind;

// Returns the weights of a cost that was read, highest priority first.
std::vector<std::int64_t> weights(const std::expected<Cost, LineRefusalKind> &cost) {
    REQUIRE(cost.has_value());
    return cost->weights() | std::ranges::to<std::vector>();
}

// Returns the positional cost that weights spell, which must be well formed.
Cost positional(std::string_view weights) {
    std::expected<Cost, LineRefusalKind> cost = Cost::positional(weights);
    REQUIRE(cost.has_value());
    return *std::move(cost);
}

// Returns the levelled cost that pairs spell, which must be well formed.
Cost levelled(std::string_view pairs) {
    std::expected<Cost, LineRefusalKind> cost = Cost::levelled(pairs);
    REQUIRE(cost.has_value());
    return *std::move(cost);
}

} // namespace

TEST_CASE("a positional cost keeps its weights in the order printed") {
    CHECK(weights(Cost::positional("2")) == std::vector<std::int64_t>{2});
    CHECK(weights(Cost::positional("1 0")) == std::vector<std::int64_t>{1, 0});
}

TEST_CASE("a levelled cost orders its weights from the highest level down") {
    CHECK(weights(Cost::levelled("1@2 0@1")) == std::vector<std::int64_t>{1, 0});
    CHECK(weights(Cost::levelled("0@1 1@2")) == std::vector<std::int64_t>{1, 0});
}

TEST_CASE("costs of one shape compare by their highest priority first") {
    CHECK(positional("1 1") > positional("1 0"));
    CHECK(positional("0 9") < positional("1 0"));
    CHECK(levelled("0@2 9@1") < levelled("1@2 0@1"));
}

TEST_CASE("costs of one shape with the same weights are equal") {
    CHECK(positional("1 0") == positional("1 0"));
    CHECK(levelled("1@2 0@1") == levelled("0@1 1@2"));
}

TEST_CASE("costs of different length differ in shape") {
    CHECK_FALSE(positional("1 0").same_shape(positional("2")));
}

TEST_CASE("positional costs of equal length have the same shape") {
    CHECK(positional("1 0").same_shape(positional("5 7")));
}

TEST_CASE("levelled costs at the same levels have the same shape") {
    CHECK(levelled("1@2 0@1").same_shape(levelled("5@2 7@1")));
}

TEST_CASE("costs with different levels differ in shape") {
    CHECK_FALSE(levelled("1@2").same_shape(levelled("1@1")));
}

TEST_CASE("a positional and a levelled cost differ in shape") {
    CHECK_FALSE(positional("1").same_shape(levelled("1@1")));
    CHECK_FALSE(levelled("1@1").same_shape(positional("1")));
}

TEST_CASE("costs with different levels are unordered") {
    CHECK((levelled("1@2") <=> levelled("1@1")) == std::partial_ordering::unordered);
    CHECK(levelled("1@2") != levelled("1@1"));
}

TEST_CASE("costs of different length are unordered") {
    CHECK((positional("1 0") <=> positional("2")) == std::partial_ordering::unordered);
    CHECK(positional("1 0") != positional("1"));
}

TEST_CASE("a positional and a levelled cost are unordered") {
    CHECK((positional("1") <=> levelled("1@1")) == std::partial_ordering::unordered);
    CHECK(positional("1") != levelled("1@1"));
}

TEST_CASE("a negative weight is a weight") {
    CHECK(weights(Cost::positional("-5")) == std::vector<std::int64_t>{-5});
}

TEST_CASE("the extreme 64-bit weights are weights") {
    CHECK(weights(Cost::positional("9223372036854775807 -9223372036854775808")) ==
          std::vector<std::int64_t>{std::numeric_limits<std::int64_t>::max(),
                                    std::numeric_limits<std::int64_t>::min()});
}

TEST_CASE("a weight beyond 64 bits is refused") {
    const auto out_of_range = std::unexpected(LineRefusalKind::cost_out_of_range);
    SECTION("positional") {
        const std::string_view weights =
            GENERATE("9223372036854775808", "-9223372036854775809", "1 9223372036854775808");
        CAPTURE(weights);
        CHECK(Cost::positional(weights) == out_of_range);
    }
    SECTION("levelled") { CHECK(Cost::levelled("9223372036854775808@1") == out_of_range); }
}

TEST_CASE("a level beyond 64 bits is refused") {
    CHECK(Cost::levelled("1@9223372036854775808") ==
          std::unexpected(LineRefusalKind::cost_out_of_range));
}

TEST_CASE("malformed costs are refused") {
    const auto malformed = std::unexpected(LineRefusalKind::malformed_cost);
    SECTION("positional") {
        const std::string_view weights = GENERATE("x", "", "1  0", " 1", "1 ", "+1", "1.5", "1@1",
                                                  "0x1", "1,0", "1x", "99999999999999999999x");
        CAPTURE(weights);
        CHECK(Cost::positional(weights) == malformed);
    }
    SECTION("levelled") {
        const std::string_view pairs = GENERATE("1@", "1@2 3@2", "", "1", "@1", "1@1@1", "1@x",
                                                "x@1", "1@1  0@2", "1@1,0@2", "1@2 0@1 ");
        CAPTURE(pairs);
        CHECK(Cost::levelled(pairs) == malformed);
    }
}
