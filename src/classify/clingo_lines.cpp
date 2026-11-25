#include "clingo_lines.hpp"

#include "clasp_lines.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"

#include <expected>
#include <optional>
#include <string_view>

namespace mkatoms {

bool ClingoLines::is_banner(std::string_view line) noexcept {
    return is_clasp_banner(line, banner_name);
}

std::expected<Event, LineRefusalKind> ClingoLines::classify(std::string_view line) {
    return clasp_.classify(line);
}

std::optional<Event> ClingoLines::finish() const noexcept { return clasp_.finish(); }

} // namespace mkatoms
