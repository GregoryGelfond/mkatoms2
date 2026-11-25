#include "dlv_lines.hpp"

#include "brace_lines.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"

#include <expected>
#include <optional>
#include <string_view>

namespace mkatoms {

bool DlvLines::is_banner(std::string_view line) noexcept {
    return is_brace_banner(line, banner_prefix);
}

std::expected<Event, LineRefusalKind> DlvLines::classify(std::string_view line) {
    return brace_.classify(line);
}

std::optional<Event> DlvLines::finish() const noexcept { return brace_.finish(); }

} // namespace mkatoms
