#ifndef MKATOMS_ZETESIS_LINES_HPP
#define MKATOMS_ZETESIS_LINES_HPP

#include "classification.hpp"
#include "clingo_family.hpp"
#include "event.hpp"

#include <cstdint>
#include <optional>
#include <string_view>

namespace mkatoms {

// Whether a line is zetesis's banner: zetesis, its version, then " |".
[[nodiscard]] bool is_zetesis_banner(std::string_view line) noexcept;

// Classifies zetesis's output lines.
class ZetesisLines : public clingo_family::EndGivesNoEvent {
  public:
    // Returns a line's event or refuses a misplaced line; an Entries event refers to the line.
    [[nodiscard]] Classification classify(std::string_view line);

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
    Classification preamble_line(std::string_view line);

    // Classifies an answer set's entry line.
    Event entry_line(std::string_view line) noexcept;

    // Classifies the line after an answer set's entry line.
    Classification after_entries_line(std::string_view line);

    // Classifies a protocol line between answer sets.
    Classification protocol_line(std::string_view line);

    // Returns the event of a line the protocol lists, if it does, where no answer set is open; an
    // answer header gives header.
    std::optional<Classification> listed_event(std::string_view line, Cue header);

    // Returns the conclusion that a line states, if it states one, and enters the postamble, just
    // after a line stating how far the search got when the result is unknown.
    std::optional<Cue> conclusion_event(std::string_view line);

    // Classifies a line of the postamble.
    Classification postamble_line(std::string_view line);

    // Classifies the line after one stating how far the search got, which a proved optimum may be.
    Classification coverage_stated_line(std::string_view line);

    Stage stage_ = Stage::preamble;
};

} // namespace mkatoms

#endif // MKATOMS_ZETESIS_LINES_HPP
