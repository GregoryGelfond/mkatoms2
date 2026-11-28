#ifndef MKATOMS_CLINGCON_LINES_HPP
#define MKATOMS_CLINGCON_LINES_HPP

#include "clasp_lines.hpp"
#include "classification.hpp"
#include "clingo_family.hpp"
#include "mkatoms/event.hpp"

#include <cstdint>
#include <string_view>

namespace mkatoms {

// Classifies clingcon's output lines: clasp's, with each answer set's assignments and cost.
class ClingconLines : public clingo_family::EndGivesNoEvent {
  public:
    // Returns a line's event or refuses a misplaced line; an Entries or Assignments event refers
    // to the line.
    [[nodiscard]] Classification classify(std::string_view line);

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
    Classification outside_line(std::string_view line);

    // Classifies a line as clasp does, noting the block that its event begins.
    Classification clasp_line(std::string_view line);

    // Returns the block that an event of clasp's begins.
    static Block block_after(const Event &event) noexcept;

    // Classifies the line after an answer set's entry line.
    Classification after_entries_line(std::string_view line);

    // Classifies an answer set's assignment line.
    Event assignment_line(std::string_view line) noexcept;

    // Classifies the line after an answer set's assignment line.
    Classification after_assignments_line(std::string_view line);

    ClaspLines clasp_;
    Block block_ = Block::outside;
};

} // namespace mkatoms

#endif // MKATOMS_CLINGCON_LINES_HPP
