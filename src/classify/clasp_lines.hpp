#ifndef MKATOMS_CLASP_LINES_HPP
#define MKATOMS_CLASP_LINES_HPP

#include "classification.hpp"
#include "clingo_family.hpp"
#include "event.hpp"

#include <cstdint>
#include <optional>
#include <string_view>

namespace mkatoms {

// Whether a line is a clasp-based solver's banner: banner_name, " version " and a version.
[[nodiscard]] bool is_clasp_banner(std::string_view line, std::string_view banner_name) noexcept;

// Whether a line is an answer header that states the time its answer set was found.
[[nodiscard]] bool is_timed_answer_header(std::string_view line) noexcept;

// Classifies the lines that clasp's text output prints for a clasp-based solver, with the
// assignments and the cost that clingcon prints in each answer set.
class ClaspLines : public clingo_family::EndGivesNoEvent {
  public:
    // Returns a line's event or refuses a misplaced line; an Entries or Assignments event refers
    // to the line.
    [[nodiscard]] Classification classify(std::string_view line);

  private:
    // Where the classifier stands in clasp's output.
    enum class Stage : std::uint8_t {
        preamble,            // before the solving starts
        protocol,            // solving, before the first answer set or between answer sets
        entry_line,          // after an answer header, whose entry line comes next
        after_entries,       // after an entry line, which Assignment: or clasp's cost may follow
        assignment_line,     // after Assignment:, whose assignment line comes next
        after_assignments,   // after an assignment line, which either cost line may follow
        after_clingcon_cost, // after clingcon's cost line, which clasp's may follow
        summary,             // after the conclusion, in the summary
        detailed_statistics, // after the summary, in the sections of detailed statistics
    };

    // Whether an answer set completed without a cost line.
    enum class AnswerWithoutCostLine : std::uint8_t { none, completed };

    // Whether the summary's previous line was its Optimum statistic.
    enum class PreviousLine : std::uint8_t { other, optimum };

    // Classifies a line of the preamble.
    Classification preamble_line(std::string_view line);

    // Classifies a protocol line between answer sets.
    Classification protocol_line(std::string_view line);

    // Classifies an answer set's entry line, refusing a cost line in its place.
    Classification entry_line(std::string_view line);

    // Classifies the line after an answer set's entry line.
    Classification after_entries_line(std::string_view line);

    // Classifies an answer set's assignment line.
    Event assignment_line(std::string_view line) noexcept;

    // Classifies the line after an answer set's assignment line.
    Classification after_assignments_line(std::string_view line);

    // Classifies the line after an answer set's other lines, which clasp's cost line may be.
    Classification after_answer_line(std::string_view line);

    // Returns the event of a line the protocol lists, if it does, where no answer set is open.
    std::optional<Classification> listed_event(std::string_view line);

    // Returns the kind of refusal of a cost line, of a line that begins like Assignment:, or of one
    // that begins like an answer header but is none, where no answer set is open, if the line is
    // one.
    [[nodiscard]] std::optional<LineRefusalKind> answer_line_refusal(std::string_view line) const;

    // Returns the conclusion that a line states, if it states one, and begins the summary.
    std::optional<Cue> conclusion_event(std::string_view line);

    // Classifies a line of the summary, which right after Optimum shows whether the run optimised.
    Classification summary_line(std::string_view line);

    // Returns the event that a line of the summary gives by itself.
    Classification summary_line_event(std::string_view line);

    // Returns the event a statistic of the summary gives, by its key and value.
    Classification summary_statistic(std::string_view key, std::string_view value);

    // Returns a model count's event: N exhausted the search, N+ is skipped, and any other count is
    // refused.
    [[nodiscard]] static Classification model_count(std::string_view count);

    // Classifies a line of the detailed statistics.
    [[nodiscard]] static Classification detailed_statistics_line(std::string_view line);

    // Begins the answer set whose header is numbered number.
    Cue begin_answer(std::uint64_t number) noexcept;

    // Whether a line starts a run, a solve call or an answer set, or states a conclusion.
    [[nodiscard]] static bool starts_or_concludes(std::string_view line) noexcept;

    Stage stage_ = Stage::preamble;
    std::optional<std::uint64_t> last_answer_number_;
    AnswerWithoutCostLine answer_without_cost_line_ = AnswerWithoutCostLine::none;
    PreviousLine previous_line_ = PreviousLine::other;
};

} // namespace mkatoms

#endif // MKATOMS_CLASP_LINES_HPP
