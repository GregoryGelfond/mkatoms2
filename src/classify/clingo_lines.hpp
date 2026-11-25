#ifndef MKATOMS_CLINGO_LINES_HPP
#define MKATOMS_CLINGO_LINES_HPP

#include "clasp_lines.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/lifetime.hpp"
#include "mkatoms/refusal.hpp"

#include <expected>
#include <optional>
#include <string_view>

namespace mkatoms {

// Classifies clingo's output lines.
class ClingoLines {
  public:
    // Whether a line is clingo's banner.
    [[nodiscard]] static bool is_banner(std::string_view line) noexcept;

    // Returns a line's event or refuses a misplaced line; an Entries event views the line.
    [[nodiscard]] std::expected<Event, RefusalKind> classify(std::string_view line);

    // Returns the event the end of the transcript gives, which is none.
    [[nodiscard]] std::optional<Event> finish() const noexcept;

  private:
    // The name that clingo's banner gives it.
    static constexpr std::string_view program = "clingo";

    ClaspLines clasp_{program};
};

} // namespace mkatoms

#endif // MKATOMS_CLINGO_LINES_HPP
