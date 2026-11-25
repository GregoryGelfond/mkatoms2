#ifndef MKATOMS_DIGITS_HPP
#define MKATOMS_DIGITS_HPP

#include <algorithm>
#include <cstddef>
#include <string_view>

namespace mkatoms {

// Returns the length of the decimal digits a text begins with.
[[nodiscard]] constexpr std::size_t leading_digits(std::string_view text) noexcept {
    constexpr std::string_view digits = "0123456789";
    return std::min(text.find_first_not_of(digits), text.size());
}

} // namespace mkatoms

#endif // MKATOMS_DIGITS_HPP
