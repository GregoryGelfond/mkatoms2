#ifndef MKATOMS_CLINGCON_LINES_HPP
#define MKATOMS_CLINGCON_LINES_HPP

#include "clasp_lines.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"

#include <cstdint>
#include <expected>
#include <optional>
#include <string_view>

namespace mkatoms {

// Classifies clingcon's output lines: clasp's, with each answer set's assignments and cost.
class ClingconLines {
  public:
    // Whether a line is clingcon's banner.
    [[nodiscard]] static bool is_banner(std::string_view line) noexcept;

    // Returns a line's event or refuses a misplaced line; Entries and Assignments view the line.
    [[nodiscard]] std::expected<Event, LineRefusalKind> classify(std::string_view line);

    // Returns the event the end of the transcript gives, which is none.
    [[nodiscard]] static std::optional<Event> finish() noexcept;

  private:
    // Where the classifier stands with respect to the assignment and cost lines clingcon adds.
    enum class Block : std::uint8_t {
        outside,           // where none of clingcon's own lines may follow
        entry_line,        // after an answer header, whose entry line comes next, whatever it is
        after_entries,     // after an entry line, which Assignment: may follow
        assignment_line,   // after Assignment:, whose assignment line comes next
        after_assignments, // after an assignment line, which a cost line may follow
        concluded,         // after the conclusion, where every line is clasp's
    };

    // Classifies a line where none of clingcon's own lines may follow.
    std::expected<Event, LineRefusalKind> outside_line(std::string_view line);

    // Classifies a line as clasp does, noting the block that its event begins.
    std::expected<Event, LineRefusalKind> clasp_line(std::string_view line);

    // Returns the block that an event of clasp's begins.
    static Block block_after(const Event &event) noexcept;

    // Classifies the line after an answer set's entry line.
    std::expected<Event, LineRefusalKind> after_entries_line(std::string_view line);

    // Classifies an answer set's assignment line.
    Event assignment_line(std::string_view line) noexcept;

    // Classifies the line after an answer set's assignment line.
    std::expected<Event, LineRefusalKind> after_assignments_line(std::string_view line);

    // The name that begins clingcon's banner.
    static constexpr std::string_view banner_name = "clingcon";

    ClaspLines clasp_;
    Block block_ = Block::outside;
};

} // namespace mkatoms

#endif // MKATOMS_CLINGCON_LINES_HPP
