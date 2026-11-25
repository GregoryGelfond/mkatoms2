#ifndef MKATOMS_CLASP_LINES_HPP
#define MKATOMS_CLASP_LINES_HPP

#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"

#include <cstdint>
#include <expected>
#include <optional>
#include <string_view>

namespace mkatoms {

// Whether a line is a clasp-based solver's banner: banner_name, " version " and a version.
[[nodiscard]] bool is_clasp_banner(std::string_view line, std::string_view banner_name) noexcept;

// Whether a line is an answer header that states the time its answer set was found.
[[nodiscard]] bool is_timed_answer_header(std::string_view line) noexcept;

// Classifies the lines that clasp's text output prints for a clasp-based solver.
class ClaspLines {
  public:
    // Returns a line's event or refuses a misplaced line; an Entries event views the line.
    [[nodiscard]] std::expected<Event, LineRefusalKind> classify(std::string_view line);

    // Returns the event the end of the transcript gives, which is none.
    [[nodiscard]] static std::optional<Event> finish() noexcept;

  private:
    // Where the classifier stands in clasp's output.
    enum class Stage : std::uint8_t {
        preamble,               // before the solving starts
        protocol,               // solving, before the first answer set or between answer sets
        entry_line,             // after an answer header, whose entry line comes next
        after_entries,          // after an answer set's entry line, which its cost may follow
        summary,                // after the conclusion, in the summary
        incomplete_run_summary, // the same, once the run is shown incomplete
        detailed_statistics,    // after the summary, in the sections of detailed statistics
    };

    // Whether an answer set completed without a cost line.
    enum class AnswerWithoutCostLine : std::uint8_t { none, completed };

    // Whether the summary's previous line was its Optimum statistic.
    enum class PreviousLine : std::uint8_t { other, optimum };

    // Classifies a line of the preamble.
    std::expected<Event, LineRefusalKind> preamble_line(std::string_view line);

    // Classifies a protocol line between answer sets.
    std::expected<Event, LineRefusalKind> protocol_line(std::string_view line);

    // Classifies an answer set's entry line, refusing a cost line in its place.
    std::expected<Event, LineRefusalKind> entry_line(std::string_view line);

    // Classifies the line after an answer set's entry line.
    std::expected<Event, LineRefusalKind> after_entries_line(std::string_view line);

    // Returns the event of a line the protocol lists, if it does, where no answer set is open.
    std::optional<std::expected<Event, LineRefusalKind>> listed_event(std::string_view line);

    // Refuses a cost line, or a line that begins like an answer header but is none, where no answer
    // set is open, if the line is one.
    [[nodiscard]] std::optional<std::expected<Event, LineRefusalKind>>
    answer_line_refusal(std::string_view line) const;

    // Returns the event of the conclusion that a line states, if it states one, and begins the
    // summary.
    std::optional<std::expected<Event, LineRefusalKind>> conclusion_event(std::string_view line);

    // Classifies a line of the summary, which right after Optimum shows whether the run optimised.
    std::expected<Event, LineRefusalKind> summary_line(std::string_view line);

    // Returns the event that a line of the summary gives by itself.
    std::expected<Event, LineRefusalKind> summary_line_event(std::string_view line);

    // Returns the event a statistic of the summary gives, by its key and value.
    std::expected<Event, LineRefusalKind> summary_statistic(std::string_view key,
                                                            std::string_view value);

    // Returns a model count's event: N exhausted, N+ stopped at a limit, or nothing if incomplete.
    [[nodiscard]] std::expected<Event, LineRefusalKind> model_count(std::string_view count) const;

    // Classifies a line of the detailed statistics.
    [[nodiscard]] static std::expected<Event, LineRefusalKind>
    detailed_statistics_line(std::string_view line);

    // Begins the answer set whose header is numbered number.
    Event begin_answer(std::uint64_t number) noexcept;

    // Whether a line starts a run, a solve call or an answer set, or states a conclusion.
    [[nodiscard]] static bool starts_or_concludes(std::string_view line) noexcept;

    Stage stage_ = Stage::preamble;
    std::optional<std::uint64_t> last_answer_number_;
    AnswerWithoutCostLine answer_without_cost_line_ = AnswerWithoutCostLine::none;
    PreviousLine previous_line_ = PreviousLine::other;
};

} // namespace mkatoms

#endif // MKATOMS_CLASP_LINES_HPP
