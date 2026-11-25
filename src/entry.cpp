#include "mkatoms/entry.hpp"

#include "entry_reading.hpp"
#include "mkatoms/refusal.hpp"
#include "term_scanner.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <ranges>
#include <string_view>
#include <utility>
#include <vector>

namespace mkatoms {

namespace {

// Returns the kind of entry that a well-formed term is.
EntryKind kind_of(std::string_view term) {
    if (begins_with_symbol(term)) {
        return EntryKind::positive_atom;
    }
    if (term.starts_with('-') && begins_with_symbol(term | std::views::drop(1))) {
        return EntryKind::negated_atom;
    }
    return EntryKind::shown_term;
}

} // namespace

std::string_view spelling(Separator separator) noexcept {
    switch (separator) {
    case Separator::space:
        return " ";
    case Separator::comma_space:
        return ", ";
    }
    std::unreachable();
}

std::optional<Entry> leading_entry(TermScanner &scanner, std::string_view text) {
    return scanner.term_length(text).transform([text](std::size_t length) {
        const std::string_view term = text | std::views::take(length);
        return Entry{.text = term, .kind = kind_of(term)};
    });
}

std::size_t extent(const Entry &entry) noexcept { return entry.text.size(); }

std::expected<void, LineRefusalKind> split_entries(std::string_view line, Separator separator,
                                                   std::vector<Entry> &entries) {
    entries.clear();
    const auto keep = [&entries](const Entry &entry) { entries.push_back(entry); };
    return read_entries(line, separator, keep)
        .or_else([&entries](LineRefusalKind refusal) -> std::expected<void, LineRefusalKind> {
            entries.clear();
            return std::unexpected(refusal);
        });
}

} // namespace mkatoms
