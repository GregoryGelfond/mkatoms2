#ifndef MKATOMS_SEPARATED_HPP
#define MKATOMS_SEPARATED_HPP

#include "mkatoms/refusal.hpp"

#include <concepts>
#include <cstddef>
#include <expected>
#include <optional>
#include <string_view>
#include <type_traits>

namespace mkatoms {

// An element of a separated line, whose extent is the length of the text it spans.
template <typename Element>
concept SeparatedElement = requires(const Element &element) {
    { extent(element) } -> std::same_as<std::size_t>;
};

// Reads an element from the front of a text, giving nothing if no element begins there.
template <typename ReadElement, typename Element>
concept ElementReader = std::invocable<ReadElement &, const std::string_view &> &&
                        std::same_as<std::invoke_result_t<ReadElement &, const std::string_view &>,
                                     std::optional<Element>>;

// Keeps an element that its line confirms.
template <typename Keep, typename Element>
concept ElementKeeper = std::invocable<Keep &, const Element &>;

// Keeps each element that a separator or the line's end follows; callers discard a refused line's.
template <SeparatedElement Element, ElementReader<Element> ReadElement, ElementKeeper<Element> Keep>
[[nodiscard]] std::expected<void, LineRefusalKind>
read_separated(std::string_view line, std::string_view separator, LineRefusalKind malformed,
               ReadElement read_element, Keep keep) {
    if (line.empty()) {
        return {};
    }
    std::string_view rest = line;
    while (true) {
        const std::optional<Element> element = read_element(rest);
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
