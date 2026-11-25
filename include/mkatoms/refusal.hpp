#ifndef MKATOMS_REFUSAL_HPP
#define MKATOMS_REFUSAL_HPP

#include "mkatoms/lifetime.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace mkatoms {

// The kinds of line that mkatoms refuses to read.
enum class LineRefusalKind : std::uint8_t {
    unrecognised_input,
    contradicting_banner,
    unrecognised_line,
    malformed_entry,
    malformed_assignment,
    malformed_cost,
    cost_out_of_range,
    cost_shape_changed,
    cost_worsened,
    better_after_settled,
    unsupported_mode,
};

// The kinds of refusal: each kind of line that mkatoms refuses to read, and a shown term that the
// facts view cannot write.
enum class RefusalKind : std::uint8_t {
    unrecognised_input,
    contradicting_banner,
    unrecognised_line,
    malformed_entry,
    malformed_assignment,
    malformed_cost,
    cost_out_of_range,
    cost_shape_changed,
    cost_worsened,
    better_after_settled,
    unsupported_mode,
    shown_term_as_fact,
};

// Returns the refusal kind of a line refusal kind, which has its name.
[[nodiscard]] RefusalKind refusal_kind(LineRefusalKind kind) noexcept;

// Returns the phrase that describes a refusal kind.
[[nodiscard]] std::string_view describe(RefusalKind kind) noexcept;

// A refusal of the shown term of an emitted answer set that the facts view cannot write.
struct TermRefusal {
    std::string term;

    friend bool operator==(const TermRefusal &, const TermRefusal &) = default;
};

// The most bytes of a refused line or term that a refusal's excerpt holds.
inline constexpr std::size_t excerpt_bytes = 80;

// Returns the start of a refused line or term that its excerpt holds, cut at a character boundary.
[[nodiscard]] std::string_view excerpt_of(std::string_view text MKATOMS_LIFETIME_BOUND) noexcept;

// A statement that the transcript cannot be read, at the line where reading stopped.
struct Refusal {
    std::uint64_t line;
    RefusalKind kind;
    std::string excerpt; // the start of the refused line or term, as excerpt_of gives it

    friend bool operator==(const Refusal &, const Refusal &) = default;
};

} // namespace mkatoms

#endif // MKATOMS_REFUSAL_HPP
