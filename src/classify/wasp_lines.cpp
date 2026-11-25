#include "wasp_lines.hpp"

#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"

#include <expected>
#include <optional>
#include <string_view>

namespace mkatoms {

std::expected<Event, RefusalKind> WaspLines::classify(std::string_view line) {
    return brace_.classify(line);
}

std::optional<Event> WaspLines::finish() const noexcept { return brace_.finish(); }

} // namespace mkatoms
