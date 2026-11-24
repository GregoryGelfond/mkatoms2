#ifndef MKATOMS_TERM_SCANNER_HPP
#define MKATOMS_TERM_SCANNER_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace mkatoms {

// Whether text begins with a symbol: underscores, then a lowercase letter.
[[nodiscard]] bool begins_with_symbol(std::string_view text);

// Returns the length of the integer that text begins with, if it begins with one.
[[nodiscard]] std::optional<std::size_t> integer_length(std::string_view text);

// Reads ground terms as solvers print them.
class TermScanner {
  public:
    // Returns the length of the term that text begins with, if it begins with one.
    [[nodiscard]] std::optional<std::size_t> term_length(std::string_view text);

  private:
    // A parenthesised group: a symbol's arguments, or a tuple.
    enum class Group : std::uint8_t { arguments, tuple };

    // Where the scanner stands in a term.
    enum class State : std::uint8_t { before_term, before_term_or_close, after_symbol, after_term };

    // A move of the scanner: the state it leads to and the length of text it reads.
    struct Step {
        State next;
        std::size_t length;
    };

    // Returns the move from state over the text that remains, if there is one.
    std::optional<Step> advance(State state, std::string_view rest);

    // Returns the move that reads the start of a term, if rest begins with one.
    std::optional<Step> begin_term(std::string_view rest);

    // Returns the move after a term inside a group: a comma or a closing parenthesis.
    std::optional<Step> continue_group(std::string_view rest);

    // Opens a group.
    Step open(Group group);

    // Closes the innermost open group.
    Step close() noexcept;

    std::vector<Group> open_groups_;
};

} // namespace mkatoms

#endif // MKATOMS_TERM_SCANNER_HPP
