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
    [[nodiscard]] std::expected<Event, RefusalKind> classify(std::string_view line);

    // Returns the event the end of the transcript gives, which is none.
    [[nodiscard]] std::optional<Event> finish() const noexcept;

  private:
    // Where the classifier stands in the lines clingcon prints after an answer set's entry line.
    enum class Block : std::uint8_t {
        outside,           // where none of clingcon's own lines may follow
        after_entries,     // after an entry line, which Assignment: may follow
        assignment_line,   // after Assignment:, whose assignment line comes next
        after_assignments, // after an assignment line, which a cost line may follow
    };

    // Classifies a line as clasp does, noting where an answer set's entry line was read.
    std::expected<Event, RefusalKind> clasp_line(std::string_view line);

    // Classifies the line after an answer set's entry line.
    std::expected<Event, RefusalKind> after_entries_line(std::string_view line);

    // Classifies an answer set's assignment line.
    Event assignment_line(std::string_view line) noexcept;

    // Classifies the line after an answer set's assignment line.
    std::expected<Event, RefusalKind> after_assignments_line(std::string_view line);

    // The name that begins clingcon's banner.
    static constexpr std::string_view banner_name = "clingcon";

    ClaspLines clasp_;
    Block block_ = Block::outside;
};

} // namespace mkatoms

#endif // MKATOMS_CLINGCON_LINES_HPP
