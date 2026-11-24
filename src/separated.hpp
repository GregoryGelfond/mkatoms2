#ifndef MKATOMS_SEPARATED_HPP
#define MKATOMS_SEPARATED_HPP

#include "mkatoms/refusal.hpp"

#include <concepts>
#include <cstddef>
#include <expected>
#include <optional>
#include <string_view>

namespace mkatoms {

// Reads a line of items joined by separator; read_item reads one and gives its length, or nothing.
template <std::invocable<std::string_view> ReadItem>
[[nodiscard]] std::expected<void, RefusalKind>
read_separated(std::string_view line, std::string_view separator, RefusalKind malformed,
               ReadItem read_item) {
    if (line.empty()) {
        return {};
    }
    std::string_view rest = line;
    while (true) {
        const std::optional<std::size_t> length = read_item(rest);
        if (!length) {
            return std::unexpected(malformed);
        }
        rest.remove_prefix(*length);
        if (rest.empty()) {
            return {};
        }
        if (!rest.starts_with(separator)) {
            return std::unexpected(malformed);
        }
        rest.remove_prefix(separator.size());
    }
}

} // namespace mkatoms

#endif // MKATOMS_SEPARATED_HPP
