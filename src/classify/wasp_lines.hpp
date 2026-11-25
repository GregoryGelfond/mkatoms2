#ifndef MKATOMS_WASP_LINES_HPP
#define MKATOMS_WASP_LINES_HPP

#include "brace_lines.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"

#include <expected>
#include <optional>
#include <string_view>

namespace mkatoms {

// Classifies WASP's output lines.
class WaspLines {
  public:
    // Whether a line is WASP's banner.
    [[nodiscard]] static bool is_banner(std::string_view line) noexcept;

    // Returns a line's event or refuses a misplaced line; an Entries event views the line.
    [[nodiscard]] std::expected<Event, LineRefusalKind> classify(std::string_view line);

    // Returns the event the end of the transcript gives.
    [[nodiscard]] std::optional<Event> finish() const noexcept;

  private:
    // The text before the version in WASP's banner, such as WASP 2.0.
    static constexpr std::string_view banner_prefix = "WASP ";

    BraceLines brace_;
};

} // namespace mkatoms

#endif // MKATOMS_WASP_LINES_HPP
