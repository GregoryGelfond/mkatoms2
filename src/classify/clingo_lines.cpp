#include "clingo_lines.hpp"

#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"

#include <expected>
#include <optional>
#include <string_view>

namespace mkatoms {

std::expected<Event, RefusalKind> ClingoLines::classify(std::string_view line) {
    return clasp_.classify(line);
}

std::optional<Event> ClingoLines::finish() const noexcept { return clasp_.finish(); }

} // namespace mkatoms
