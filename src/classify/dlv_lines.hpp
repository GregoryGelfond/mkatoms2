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
    // Whether a line is DLV's banner.
    [[nodiscard]] static bool is_banner(std::string_view line) noexcept;

    // Returns a line's event or refuses a misplaced line; an Entries event views the line.
    [[nodiscard]] std::expected<Event, LineRefusalKind> classify(std::string_view line);

    // Returns the event the end of the transcript gives.
    [[nodiscard]] std::optional<Event> finish() const noexcept;

  private:
    // The text before the version in DLV's banner, such as DLV 2.1.2.
    static constexpr std::string_view banner_prefix = "DLV ";

    BraceLines brace_;
};

} // namespace mkatoms

#endif // MKATOMS_DLV_LINES_HPP
