#ifndef MKATOMS_ENTRY_READING_HPP
#define MKATOMS_ENTRY_READING_HPP

#include "mkatoms/entry.hpp"
#include "mkatoms/refusal.hpp"
#include "separated.hpp"
#include "term_scanner.hpp"

#include <concepts>
#include <cstddef>
#include <expected>
#include <optional>
#include <string_view>

namespace mkatoms {

// Returns the text a separator stands for.
[[nodiscard]] std::string_view spelling(Separator separator) noexcept;

// Returns the entry that text begins with, if it begins with one.
[[nodiscard]] std::optional<Entry> leading_entry(TermScanner &scanner, std::string_view text);

// Returns the length of the text an entry spans.
[[nodiscard]] std::size_t extent(const Entry &entry) noexcept;

// Reads the entries of an answer-set line in order, passing each to keep; refuses a malformed line.
template <std::invocable<const Entry &> Keep>
[[nodiscard]] std::expected<void, RefusalKind> read_entries(std::string_view line,
                                                            Separator separator, Keep keep) {
    TermScanner scanner;
    const auto read_entry = [&scanner](std::string_view rest) {
        return leading_entry(scanner, rest);
    };
    return read_separated<Entry>(line, spelling(separator), RefusalKind::malformed_entry,
                                 read_entry, keep);
}

} // namespace mkatoms

#endif // MKATOMS_ENTRY_READING_HPP
