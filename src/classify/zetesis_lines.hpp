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
    // Whether a line is zetesis's banner: zetesis, its version, then " | ".
    [[nodiscard]] static bool is_banner(std::string_view line) noexcept;

    // Returns the event a line gives, or refuses a line zetesis does not print where it stands.
    [[nodiscard]] std::expected<Event, RefusalKind> classify(std::string_view line);

    // Returns the event the end of the transcript gives, which is none.
    [[nodiscard]] std::optional<Event> finish() const noexcept;

  private:
    // Where the classifier stands in zetesis's output.
    enum class Stage : std::uint8_t {
        preamble,   // before the first answer set or the conclusion
        entry_line, // after an answer header, whose entry line comes next
        answer,     // after an answer set's entry line, which its cost may follow
        protocol,   // after an answer set, before the next one or the conclusion
        postamble,  // after the conclusion
    };

    // Classifies a line of the preamble.
    std::expected<Event, RefusalKind> preamble_line(std::string_view line);

    // Classifies an answer set's entry line.
    Event entry_line(std::string_view line) noexcept;

    // Classifies the line after an answer set's entry line.
    std::expected<Event, RefusalKind> answer_line(std::string_view line);

    // Classifies a line where an answer set or the conclusion may begin; a header gives header.
    std::expected<Event, RefusalKind> opening_line(std::string_view line, Event header);

    // Classifies a line of the postamble.
    [[nodiscard]] static std::expected<Event, RefusalKind> postamble_line(std::string_view line);

    Stage stage_ = Stage::preamble;
};

} // namespace mkatoms

#endif // MKATOMS_ZETESIS_LINES_HPP
