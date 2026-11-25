#ifndef MKATOMS_BRACE_LINES_HPP
#define MKATOMS_BRACE_LINES_HPP

#include "mkatoms/event.hpp"
#include "mkatoms/lifetime.hpp"
#include "mkatoms/refusal.hpp"

#include <cstdint>
#include <expected>
#include <optional>
#include <string_view>

namespace mkatoms {

// Whether a line is the banner of the solver whose banner begins with banner_prefix.
[[nodiscard]] bool is_brace_banner(std::string_view line, std::string_view banner_prefix) noexcept;

// Whether a line is a brace line: an entry line between braces, such as {a, b}.
[[nodiscard]] bool is_brace_line(std::string_view line) noexcept;

// Classifies the lines the DLV family prints: answer sets between braces, costs and conclusions.
class BraceLines {
  public:
    // Reads the output of the solver whose banner begins with banner_prefix, such as "DLV 2.".
    explicit BraceLines(std::string_view banner_prefix MKATOMS_LIFETIME_BOUND) noexcept;

    // Returns a line's event or refuses a misplaced line; an Entries event views the line.
    [[nodiscard]] std::expected<Event, RefusalKind> classify(std::string_view line);

    // Returns satisfiable if answer sets were listed without a conclusion, and otherwise none.
    [[nodiscard]] std::optional<Event> finish() const noexcept;

  private:
    // Where the classifier stands in the solver's output.
    enum class Stage : std::uint8_t {
        preamble,  // before the first answer set, bound or conclusion
        searching, // after a bound, before the first answer set
        listing,   // after an answer set, before the conclusion
        concluded, // after the conclusion
    };

    // Classifies a line of the preamble.
    std::expected<Event, RefusalKind> preamble_line(std::string_view line);

    // Classifies a line before the first answer set.
    std::expected<Event, RefusalKind> searching_line(std::string_view line);

    // Returns a line's event if it may come before the first answer set: one, a bound, INCOHERENT.
    std::optional<Event> opening_event(std::string_view line);

    // Classifies a line after an answer set.
    std::expected<Event, RefusalKind> listing_line(std::string_view line);

    // Classifies a line after the conclusion.
    [[nodiscard]] std::expected<Event, RefusalKind> concluded_line(std::string_view line) const;

    std::string_view banner_prefix_;
    Stage stage_ = Stage::preamble;
};

} // namespace mkatoms

#endif // MKATOMS_BRACE_LINES_HPP
