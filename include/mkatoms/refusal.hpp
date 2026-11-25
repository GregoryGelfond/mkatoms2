#ifndef MKATOMS_REFUSAL_HPP
#define MKATOMS_REFUSAL_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace mkatoms {

// The kinds of input mkatoms refuses to read.
enum class RefusalKind : std::uint8_t {
    unrecognised_input,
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

// Returns the phrase that describes a refusal kind.
[[nodiscard]] std::string_view describe(RefusalKind kind) noexcept;

// The most bytes of a refused line that a refusal's excerpt holds.
inline constexpr std::size_t excerpt_bytes = 80;

// A statement that the transcript cannot be read, at the line where reading stopped.
struct Refusal {
    std::uint64_t line;
    RefusalKind kind;
    std::string excerpt; // the refused line, cut to its first excerpt_bytes bytes

    friend bool operator==(const Refusal &, const Refusal &) = default;
};

} // namespace mkatoms

#endif // MKATOMS_REFUSAL_HPP
