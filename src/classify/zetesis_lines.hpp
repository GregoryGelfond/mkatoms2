#ifndef MKATOMS_ZETESIS_LINES_HPP
#define MKATOMS_ZETESIS_LINES_HPP

#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"

#include <cstdint>
#include <expected>
#include <optional>
#include <string_view>

namespace mkatoms {

// Classifies zetesis's output lines.
class ZetesisLines {
  public:
    // Whether a line is zetesis's banner: zetesis, its version, then " |".
    [[nodiscard]] static bool is_banner(std::string_view line) noexcept;

    // Returns a line's event or refuses a misplaced line; an Entries event views the line.
    [[nodiscard]] std::expected<Event, LineRefusalKind> classify(std::string_view line);

    // Returns the event the end of the transcript gives, which is none.
    [[nodiscard]] static std::optional<Event> finish() noexcept;

  private:
    // Where the classifier stands in zetesis's output.
    enum class Stage : std::uint8_t {
        preamble,        // before the first answer set or the conclusion
        entry_line,      // after an answer header, whose entry line comes next
        after_entries,   // after an answer set's entry line, which its cost may follow
        protocol,        // after an answer set, before the next one or the conclusion
        postamble,       // after the conclusion
        coverage_stated, // the same, just after a line stating how far the search got
    };

    // Classifies a line of the preamble.
    std::expected<Event, LineRefusalKind> preamble_line(std::string_view line);

    // Classifies an answer set's entry line.
    Event entry_line(std::string_view line) noexcept;

    // Classifies the line after an answer set's entry line.
    std::expected<Event, LineRefusalKind> after_entries_line(std::string_view line);

    // Classifies a protocol line between answer sets.
    std::expected<Event, LineRefusalKind> protocol_line(std::string_view line);

    // Returns the event of a line the protocol lists, if it does, where no answer set is open.
    std::optional<std::expected<Event, LineRefusalKind>> listed_event(std::string_view line,
                                                                      Event header_event);

    // Classifies a line of the postamble.
    std::expected<Event, LineRefusalKind> postamble_line(std::string_view line);

    // Classifies the line after one stating how far the search got, which a proved optimum may be.
    std::expected<Event, LineRefusalKind> coverage_stated_line(std::string_view line);

    Stage stage_ = Stage::preamble;
};

} // namespace mkatoms

#endif // MKATOMS_ZETESIS_LINES_HPP
