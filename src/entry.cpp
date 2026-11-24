#include "mkatoms/entry.hpp"

#include "mkatoms/refusal.hpp"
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

// Appends the entries of a line, stopping at the first that is malformed.
std::expected<void, RefusalKind> append_entries(std::string_view line, std::string_view separator,
                                                std::vector<Entry> &entries) {
    if (line.empty()) {
        return {};
    }
    TermScanner scanner;
    std::string_view rest = line;
    while (true) {
        const std::optional<std::size_t> length = scanner.term_length(rest);
        if (!length) {
            return std::unexpected(RefusalKind::malformed_entry);
        }
        const std::string_view term = rest.substr(0, *length);
        entries.push_back(Entry{term, kind_of(term)});
        rest.remove_prefix(*length);
        if (rest.empty()) {
            return {};
        }
        if (!rest.starts_with(separator)) {
            return std::unexpected(RefusalKind::malformed_entry);
        }
        rest.remove_prefix(separator.size());
    }
}

} // namespace

std::expected<void, RefusalKind> split_entries(std::string_view line, Separator separator,
                                               std::vector<Entry> &entries) {
    entries.clear();
    const auto appended = append_entries(line, spelling(separator), entries);
    if (!appended) {
        entries.clear();
    }
    return appended;
}

} // namespace mkatoms
