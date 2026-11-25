#ifndef MKATOMS_SEPARATED_HPP
#define MKATOMS_SEPARATED_HPP

#include "mkatoms/refusal.hpp"

#include <expected>
#include <string_view>

namespace mkatoms {

// Reads a line of elements joined by separator, keeping each that the end or a separator follows.
template <typename ReadElement, typename Keep>
[[nodiscard]] std::expected<void, RefusalKind>
read_separated(std::string_view line, std::string_view separator, RefusalKind malformed,
               ReadElement read_element, Keep keep) {
    if (line.empty()) {
        return {};
    }
    std::string_view rest = line;
    while (true) {
        const auto element = read_element(rest);
        if (!element) {
            return std::unexpected(malformed);
        }
        rest.remove_prefix(extent(*element));
        const bool confirmed = rest.empty() || rest.starts_with(separator);
        if (!confirmed) {
            return std::unexpected(malformed);
        }
        keep(*element);
        if (rest.empty()) {
            return {};
        }
        rest.remove_prefix(separator.size());
    }
}

} // namespace mkatoms

#endif // MKATOMS_SEPARATED_HPP
