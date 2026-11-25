#ifndef MKATOMS_ENTRY_HPP
#define MKATOMS_ENTRY_HPP

#include "mkatoms/refusal.hpp"

#include <cstdint>
#include <expected>
#include <string_view>
#include <vector>

namespace mkatoms {

// The kinds of entry: a positive atom, a strongly negated atom, or any other ground term.
enum class EntryKind : std::uint8_t { positive_atom, negated_atom, shown_term };

// One element of an answer-set line: a ground term and its kind.
struct Entry {
    std::string_view text;
    EntryKind kind;

    friend bool operator==(const Entry &, const Entry &) = default;
};

// The text that separates the entries of an answer-set line: " " or ", ".
enum class Separator : std::uint8_t { space, comma_space };

// Replaces entries with those of an answer-set line, each viewing the line; a refusal leaves none.
[[nodiscard]] std::expected<void, RefusalKind>
split_entries(std::string_view line, Separator separator, std::vector<Entry> &entries);

} // namespace mkatoms

#endif // MKATOMS_ENTRY_HPP
