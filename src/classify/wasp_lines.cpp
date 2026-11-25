#include "wasp_lines.hpp"

#include "brace_lines.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"

#include <expected>
#include <optional>
#include <string_view>

namespace mkatoms {

bool WaspLines::is_banner(std::string_view line) noexcept {
    return is_brace_banner(line, banner_prefix);
}

std::expected<Event, LineRefusalKind> WaspLines::classify(std::string_view line) {
    return brace_.classify(line);
}

std::optional<Event> WaspLines::finish() const noexcept { return brace_.finish(); }

} // namespace mkatoms
