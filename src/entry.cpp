#include "mkatoms/entry.hpp"

#include "mkatoms/refusal.hpp"
#include "separated.hpp"
#include "term_scanner.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace mkatoms {

namespace {

// Returns the text a separator stands for.
std::string_view spelling(Separator separator) noexcept {
    switch (separator) {
    case Separator::space:
        return " ";
    case Separator::comma_space:
        return ", ";
    }
    std::unreachable();
}

// Returns the kind of entry that a well-formed term is.
EntryKind kind_of(std::string_view term) {
    if (begins_with_symbol(term)) {
        return EntryKind::atom;
    }
    if (term.starts_with('-') && begins_with_symbol(term.substr(1))) {
        return EntryKind::negated_atom;
    }
    return EntryKind::shown_term;
}

} // namespace

std::expected<void, RefusalKind> split_entries(std::string_view line, Separator separator,
                                               std::vector<Entry> &entries) {
    entries.clear();
    TermScanner scanner;
    const auto read_entry = [&scanner, &entries](std::string_view rest) {
        const std::optional<std::size_t> length = scanner.term_length(rest);
        if (length) {
            const std::string_view term = rest.substr(0, *length);
            entries.push_back(Entry{term, kind_of(term)});
        }
        return length;
    };
    return read_separated(line, spelling(separator), RefusalKind::malformed_entry, read_entry)
        .or_else([&entries](RefusalKind refusal) -> std::expected<void, RefusalKind> {
            entries.clear();
            return std::unexpected(refusal);
        });
}

} // namespace mkatoms
