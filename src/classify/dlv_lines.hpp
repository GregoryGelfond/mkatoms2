#ifndef MKATOMS_DLV_LINES_HPP
#define MKATOMS_DLV_LINES_HPP

#include "brace_lines.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"

#include <expected>
#include <optional>
#include <string_view>

namespace mkatoms {

// Classifies DLV 2's output lines.
class DlvLines {
  public:
    // Whether a line is DLV 2's banner.
    [[nodiscard]] static bool is_banner(std::string_view line) noexcept;

    // Returns the event a line gives, or refuses a line DLV 2 does not print where it stands.
    [[nodiscard]] std::expected<Event, RefusalKind> classify(std::string_view line);

    // Returns the event the end of the transcript gives.
    [[nodiscard]] std::optional<Event> finish() const noexcept;

  private:
    // The start of DLV 2's banner, such as DLV 2.1.2.
    static constexpr std::string_view banner_prefix = "DLV 2.";

    BraceLines brace_{banner_prefix};
};

} // namespace mkatoms

#endif // MKATOMS_DLV_LINES_HPP
