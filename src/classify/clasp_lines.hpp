#ifndef MKATOMS_CLASP_LINES_HPP
#define MKATOMS_CLASP_LINES_HPP

#include "mkatoms/event.hpp"
#include "mkatoms/lifetime.hpp"
#include "mkatoms/refusal.hpp"

#include <cstdint>
#include <expected>
#include <optional>
#include <string_view>

namespace mkatoms {

// Whether a line is the banner of the clasp-based solver named program, such as clingo.
[[nodiscard]] bool is_clasp_banner(std::string_view line, std::string_view program) noexcept;

// Whether a line is an answer header that states the time its answer set was found.
[[nodiscard]] bool is_timed_answer_header(std::string_view line) noexcept;

// Classifies the lines that clasp's text output prints for a clasp-based solver.
class ClaspLines {
  public:
    // Reads the output of the clasp-based solver named program, such as clingo.
    explicit ClaspLines(std::string_view program MKATOMS_LIFETIME_BOUND) noexcept;

    // Returns a line's event or refuses a misplaced line; an Entries event views the line.
    [[nodiscard]] std::expected<Event, RefusalKind> classify(std::string_view line);

    // Returns the event the end of the transcript gives, which is none.
    [[nodiscard]] std::optional<Event> finish() const noexcept;

  private:
    // Where the classifier stands in clasp's output.
    enum class Stage : std::uint8_t {
        preamble,                 // before the solving starts
        protocol,                 // solving, before the first answer set or between answer sets
        entry_line,               // after an answer header, whose entry line comes next
        answer,                   // after an answer set's entry line, which its cost may follow
        postamble,                // after the conclusion, in the summary's statistics
        incomplete_run_postamble, // the same, once the run is shown incomplete
        detailed_statistics,      // after the summary, in the sections of detailed statistics
    };

    // Classifies a line of the preamble.
    std::expected<Event, RefusalKind> preamble_line(std::string_view line);

    // Classifies a protocol line between answer sets.
    std::expected<Event, RefusalKind> protocol_line(std::string_view line);

    // Classifies an answer set's entry line.
    Event entry_line(std::string_view line) noexcept;

    // Classifies the line after an answer set's entry line.
    std::expected<Event, RefusalKind> answer_line(std::string_view line);

    // Returns the event of a line that begins an answer set or states the conclusion, if it is one.
    std::optional<std::expected<Event, RefusalKind>> opening_event(std::string_view line);

    // Classifies a line of the summary's statistics.
    std::expected<Event, RefusalKind> postamble_line(std::string_view line);

    // Returns the event a statistic of the summary gives, by its key and value.
    std::expected<Event, RefusalKind> summary_statistic(std::string_view key,
                                                        std::string_view value);

    // Returns a model count's event: N exhausted, N+ stopped at a limit, or nothing if incomplete.
    [[nodiscard]] std::expected<Event, RefusalKind> model_count(std::string_view count) const;

    // Classifies a line of the detailed statistics.
    [[nodiscard]] std::expected<Event, RefusalKind>
    detailed_statistics_line(std::string_view line) const;

    // Begins the answer set whose header is numbered number.
    Event begin_answer(std::uint64_t number) noexcept;

    // Whether a line starts a run, a solve call or an answer set, or states a conclusion.
    [[nodiscard]] bool starts_or_concludes(std::string_view line) const noexcept;

    std::string_view program_;
    Stage stage_ = Stage::preamble;
    std::optional<std::uint64_t> last_answer_number_;
};

} // namespace mkatoms

#endif // MKATOMS_CLASP_LINES_HPP
