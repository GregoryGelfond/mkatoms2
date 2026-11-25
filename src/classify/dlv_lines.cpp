#include "dlv_lines.hpp"

#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"

#include <expected>
#include <optional>
#include <string_view>

namespace mkatoms {

std::expected<Event, RefusalKind> DlvLines::classify(std::string_view line) {
    return brace_.classify(line);
}

std::optional<Event> DlvLines::finish() const noexcept { return brace_.finish(); }

} // namespace mkatoms
