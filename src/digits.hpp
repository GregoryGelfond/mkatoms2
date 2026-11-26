#ifndef MKATOMS_DIGITS_HPP
#define MKATOMS_DIGITS_HPP

#include <algorithm>
#include <charconv>
#include <concepts>
#include <cstddef>
#include <expected>
#include <memory>
#include <string_view>
#include <system_error>

namespace mkatoms {

// Returns how many decimal digits a text begins with.
[[nodiscard]] constexpr std::size_t leading_digit_count(std::string_view text) noexcept {
    constexpr std::string_view digits = "0123456789";
    return std::min(text.find_first_not_of(digits), text.size());
}

// Returns the integer that the whole of text spells in decimal digits, which a minus sign may
// precede for a signed Integer: std::errc::result_out_of_range for one beyond Integer's range, and
// std::errc::invalid_argument for any other text.
template <std::integral Integer>
[[nodiscard]] std::expected<Integer, std::errc> integer_spelled_by(std::string_view text) noexcept {
    Integer value{};
    const auto [end, error] =
        std::from_chars(std::to_address(text.begin()), std::to_address(text.end()), value);
    if (end != std::to_address(text.end())) {
        return std::unexpected(std::errc::invalid_argument);
    }
    if (error != std::errc{}) {
        return std::unexpected(error);
    }
    return value;
}

} // namespace mkatoms

#endif // MKATOMS_DIGITS_HPP
