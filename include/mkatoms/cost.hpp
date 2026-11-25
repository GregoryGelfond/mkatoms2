#ifndef MKATOMS_COST_HPP
#define MKATOMS_COST_HPP

#include "mkatoms/lifetime.hpp"
#include "mkatoms/refusal.hpp"

#include <compare>
#include <cstdint>
#include <expected>
#include <span>
#include <string_view>
#include <vector>

namespace mkatoms {

// An answer set's cost: its weights by priority, compared from the highest priority down.
class Cost {
  public:
    // Reads a cost printed as weights from the highest priority down, such as "1 0".
    [[nodiscard]] static std::expected<Cost, RefusalKind> positional(std::string_view weights);

    // Reads a cost printed as weights tagged with their levels, such as "1@2 0@1".
    [[nodiscard]] static std::expected<Cost, RefusalKind> levelled(std::string_view pairs);

    // Returns the weights, highest priority first.
    [[nodiscard]] std::span<const std::int64_t> weights() const noexcept MKATOMS_LIFETIME_BOUND;

    // Whether other has as many priorities as this cost.
    [[nodiscard]] bool same_shape(const Cost &other) const noexcept;

    friend std::strong_ordering operator<=>(const Cost &, const Cost &) = default;
    friend bool operator==(const Cost &, const Cost &) = default;

  private:
    explicit Cost(std::vector<std::int64_t> weights) noexcept;

    std::vector<std::int64_t> weights_;
};

} // namespace mkatoms

#endif // MKATOMS_COST_HPP
