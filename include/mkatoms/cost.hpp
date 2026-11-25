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
    [[nodiscard]] static std::expected<Cost, LineRefusalKind> positional(std::string_view weights);

    // Reads a cost printed as weights tagged with their levels, such as "1@2 0@1".
    [[nodiscard]] static std::expected<Cost, LineRefusalKind> levelled(std::string_view pairs);

    // Returns the weights, highest priority first.
    [[nodiscard]] std::span<const std::int64_t> weights() const noexcept MKATOMS_LIFETIME_BOUND;

    // Whether other has the same priorities: the same levels, or as many weights when positional.
    [[nodiscard]] bool same_shape(const Cost &other) const noexcept;

    // Orders costs of one shape by their weights, highest priority first; others are unordered.
    friend std::partial_ordering operator<=>(const Cost &left, const Cost &right) noexcept {
        if (!left.same_shape(right)) {
            return std::partial_ordering::unordered;
        }
        return left.weights_ <=> right.weights_;
    }

    // Whether two costs have one shape and the same weights.
    friend bool operator==(const Cost &left, const Cost &right) noexcept {
        return std::is_eq(left <=> right);
    }

  private:
    Cost(std::vector<std::int64_t> weights, std::vector<std::int64_t> levels) noexcept;

    std::vector<std::int64_t> weights_; // highest priority first
    std::vector<std::int64_t> levels_;  // the level of each weight; none for a positional cost
};

} // namespace mkatoms

#endif // MKATOMS_COST_HPP
