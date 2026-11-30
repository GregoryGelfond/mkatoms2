#include "clasp_lines.hpp"

#include "classification.hpp"
#include "clingo_family.hpp"
#include "entry.hpp"
#include "event.hpp"
#include "refusal.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <ranges>
#include <string_view>
#include <utility>

namespace mkatoms {

namespace {

// The text between a clasp-based solver's name and its version in its banner.
constexpr std::string_view version_mark = " version ";

// The start of the line that names the input.
constexpr std::string_view reading_prefix = "Reading from ";

// The line that starts a solve call.
constexpr std::string_view solving_line = "Solving...";

// The start of the header of an updated answer set.
constexpr std::string_view update_prefix = "Update: ";

// The header of an answer set's assignment line, which clingcon prints.
constexpr std::string_view assignment_header = "Assignment:";

// The start of clingcon's cost line.
constexpr std::string_view clingcon_cost_prefix = "Cost: ";

// The start of the time that may end an answer header.
constexpr std::string_view time_prefix = " (Time: ";

// The end of the time that may end an answer header.
constexpr std::string_view time_suffix = ")";

// The start of a line reporting the bounds of core-guided optimisation.
constexpr std::string_view progression_prefix = "Progression : ";

// The start of a line reporting consequences.
constexpr std::string_view consequences_prefix = "Consequences: ";

// The text between a statistic's key and its value.
constexpr std::string_view statistic_separator = ": ";

// The mark after a model count when more models may exist.
constexpr std::string_view more_models_mark = "+";

// A statistic: its key, without the spaces that pad it, and its value.
struct Statistic {
    std::string_view key;
    std::string_view value;
};

// What a summary statistic means for the run.
enum class Meaning : std::uint8_t {
    search_cut_short,
    model_count,
    optimum,
    optimisation,
    consequence_mode,
};

// A key of the summary and what its statistic means for the run.
struct MeaningfulKey {
    std::string_view key;
    Meaning meaning;
};

// The keys of the summary statistics that change the run's meaning.
constexpr std::array meaningful_keys{
    MeaningfulKey{.key = "INTERRUPTED", .meaning = Meaning::search_cut_short},
    MeaningfulKey{.key = "TIME LIMIT", .meaning = Meaning::search_cut_short},
    MeaningfulKey{.key = "Models", .meaning = Meaning::model_count},
    MeaningfulKey{.key = "Optimum", .meaning = Meaning::optimum},
    MeaningfulKey{.key = "Optimal", .meaning = Meaning::optimisation},
    MeaningfulKey{.key = "Optimization", .meaning = Meaning::optimisation},
    MeaningfulKey{.key = "Brave", .meaning = Meaning::consequence_mode},
    MeaningfulKey{.key = "Cautious", .meaning = Meaning::consequence_mode},
    MeaningfulKey{.key = "Consequences", .meaning = Meaning::consequence_mode},
};

// Returns text without the spaces around it.
std::string_view trimmed(std::string_view text) {
    const std::size_t first = text.find_first_not_of(' ');
    if (first == std::string_view::npos) {
        return {};
    }
    return text | std::views::drop(first) |
           std::views::take(text.find_last_not_of(' ') - first + 1);
}

// Returns the statistic a line states, if it has the shape key : value.
std::optional<Statistic> statistic_of(std::string_view line) {
    const std::size_t separator = line.find(statistic_separator);
    if (separator == std::string_view::npos) {
        return std::nullopt;
    }
    const std::string_view key = trimmed(line | std::views::take(separator));
    if (key.empty()) {
        return std::nullopt;
    }
    return Statistic{.key = key,
                     .value = line | std::views::drop(separator + statistic_separator.size())};
}

// Returns what a summary statistic means for the run, if its key changes the run's meaning.
std::optional<Meaning> meaning_of(std::string_view key) {
    const auto *const found = std::ranges::find(meaningful_keys, key, &MeaningfulKey::key);
    if (found == meaningful_keys.end()) {
        return std::nullopt;
    }
    return found->meaning;
}

// Returns the conclusion that a status word states, if the line is one.
std::optional<Cue> conclusion_of(std::string_view line) {
    if (line == "UNKNOWN") {
        return Cue::unknown;
    }
    return clingo_family::shared_conclusion(line);
}

// Whether an answer header states the time its answer set was found.
enum class Timing : std::uint8_t { untimed, timed };

// An answer header: its answer set's number, and whether it states the time it was found.
struct AnswerHeader {
    std::uint64_t number;
    Timing timing;
};

// Returns the answer header a line is, Answer: N or Answer: N (Time: …), if it is one.
std::optional<AnswerHeader> answer_header_of(std::string_view line) {
    if (!line.starts_with(clingo_family::answer_prefix)) {
        return std::nullopt;
    }
    const std::string_view rest = line | std::views::drop(clingo_family::answer_prefix.size());
    const std::size_t time_start = rest.find(time_prefix);
    if (time_start == std::string_view::npos) {
        return clingo_family::decimal(rest).transform([](std::uint64_t number) {
            return AnswerHeader{.number = number, .timing = Timing::untimed};
        });
    }
    if (!rest.ends_with(time_suffix)) {
        return std::nullopt;
    }
    return clingo_family::decimal(rest | std::views::take(time_start))
        .transform([](std::uint64_t number) {
            return AnswerHeader{.number = number, .timing = Timing::timed};
        });
}

} // namespace

bool is_clasp_banner(std::string_view line, std::string_view banner_name) noexcept {
    if (!line.starts_with(banner_name)) {
        return false;
    }
    const std::string_view rest = line | std::views::drop(banner_name.size());
    return rest.starts_with(version_mark) &&
           clingo_family::begins_with_version(rest | std::views::drop(version_mark.size()));
}

// NOLINTNEXTLINE(bugprone-exception-escape): transform reads the value only once there is one
bool is_timed_answer_header(std::string_view line) noexcept {
    return answer_header_of(line).transform(
               [](const AnswerHeader &header) { return header.timing; }) == Timing::timed;
}

Classification ClaspLines::classify(std::string_view line) {
    switch (stage_) {
    case Stage::preamble:
        return preamble_line(line);
    case Stage::protocol:
        return protocol_line(line);
    case Stage::entry_line:
        return entry_line(line);
    case Stage::after_entries:
        return after_entries_line(line);
    case Stage::assignment_line:
        return assignment_line(line);
    case Stage::after_assignments:
        return after_assignments_line(line);
    case Stage::after_clingcon_cost:
        return after_answer_line(line);
    case Stage::summary:
        return summary_line(line);
    case Stage::detailed_statistics:
        return detailed_statistics_line(line);
    }
    std::unreachable();
}

Classification ClaspLines::preamble_line(std::string_view line) {
    if (line == solving_line) {
        stage_ = Stage::protocol;
        return Cue::skipped;
    }
    return listed_event(line).value_or(Cue::skipped);
}

Classification ClaspLines::protocol_line(std::string_view line) {
    if (line == solving_line) {
        return std::unexpected(LineRefusalKind::unsupported_mode);
    }
    return listed_event(line).value_or(std::unexpected(LineRefusalKind::unrecognised_line));
}

Classification ClaspLines::entry_line(std::string_view line) {
    if (line.starts_with(clingo_family::cost_prefix)) {
        return std::unexpected(LineRefusalKind::unsupported_mode);
    }
    stage_ = Stage::after_entries;
    return event::Entries{.line = line, .separator = Separator::space};
}

Classification ClaspLines::after_entries_line(std::string_view line) {
    if (line == assignment_header) {
        stage_ = Stage::assignment_line;
        return Cue::assignments_follow;
    }
    return after_answer_line(line);
}

Event ClaspLines::assignment_line(std::string_view line) noexcept {
    stage_ = Stage::after_assignments;
    return event::Assignments{line};
}

Classification ClaspLines::after_assignments_line(std::string_view line) {
    if (!line.starts_with(clingcon_cost_prefix)) {
        return after_answer_line(line);
    }
    stage_ = Stage::after_clingcon_cost;
    return clingo_family::reported_cost(line | std::views::drop(clingcon_cost_prefix.size()));
}

Classification ClaspLines::after_answer_line(std::string_view line) {
    stage_ = Stage::protocol;
    if (!line.starts_with(clingo_family::cost_prefix)) {
        answer_without_cost_line_ = AnswerWithoutCostLine::completed;
        return protocol_line(line);
    }
    if (answer_without_cost_line_ == AnswerWithoutCostLine::completed) {
        return std::unexpected(LineRefusalKind::unsupported_mode);
    }
    return clingo_family::reported_cost(line | std::views::drop(clingo_family::cost_prefix.size()));
}

std::optional<Classification> ClaspLines::listed_event(std::string_view line) {
    if (line.starts_with(progression_prefix)) {
        stage_ = Stage::protocol;
        return Cue::skipped;
    }
    if (line.starts_with(update_prefix) || line.starts_with(consequences_prefix)) {
        return std::unexpected(LineRefusalKind::unsupported_mode);
    }
    if (const std::optional<AnswerHeader> header = answer_header_of(line)) {
        return begin_answer(header->number);
    }
    return answer_line_refusal(line)
        .transform([](LineRefusalKind kind) -> Classification { return std::unexpected(kind); })
        .or_else([this, line] -> std::optional<Classification> { return conclusion_event(line); });
}

std::optional<LineRefusalKind> ClaspLines::answer_line_refusal(std::string_view line) const {
    if (line.starts_with(clingo_family::cost_prefix)) {
        return answer_without_cost_line_ == AnswerWithoutCostLine::completed
                   ? LineRefusalKind::unsupported_mode
                   : LineRefusalKind::unrecognised_line;
    }
    if (line.starts_with(clingo_family::answer_prefix) || line.starts_with(assignment_header) ||
        line.starts_with(clingcon_cost_prefix)) {
        return LineRefusalKind::unrecognised_line;
    }
    return std::nullopt;
}

std::optional<Cue> ClaspLines::conclusion_event(std::string_view line) {
    return conclusion_of(line).transform([this](Cue conclusion) {
        stage_ = Stage::summary;
        return conclusion;
    });
}

Classification ClaspLines::summary_line(std::string_view line) {
    const PreviousLine previous = std::exchange(previous_line_, PreviousLine::other);
    return summary_line_event(line).transform([previous](Event classified) -> Event {
        if (previous == PreviousLine::optimum && classified != Event{Cue::optimisation_reported}) {
            return Cue::costs_not_optimised;
        }
        return classified;
    });
}

Classification ClaspLines::summary_line_event(std::string_view line) {
    if (line.empty()) {
        return Cue::skipped;
    }
    if (starts_or_concludes(line)) {
        return std::unexpected(LineRefusalKind::unsupported_mode);
    }
    if (const std::optional<Statistic> statistic = statistic_of(line)) {
        return summary_statistic(statistic->key, statistic->value);
    }
    stage_ = Stage::detailed_statistics;
    return Cue::skipped;
}

Classification ClaspLines::summary_statistic(std::string_view key, std::string_view value) {
    const std::optional<Meaning> meaning = meaning_of(key);
    if (!meaning) {
        return Cue::skipped;
    }
    switch (*meaning) {
    case Meaning::search_cut_short:
        return Cue::search_cut_short;
    case Meaning::model_count:
        return model_count(value);
    case Meaning::optimum:
        previous_line_ = PreviousLine::optimum;
        return Cue::optimisation_reported;
    case Meaning::optimisation:
        return Cue::optimisation_reported;
    case Meaning::consequence_mode:
        return std::unexpected(LineRefusalKind::unsupported_mode);
    }
    std::unreachable();
}

Classification ClaspLines::model_count(std::string_view count) {
    if (clingo_family::decimal(count)) {
        return Cue::search_exhausted;
    }
    if (!count.ends_with(more_models_mark) ||
        !clingo_family::decimal(count | std::views::take(count.size() - more_models_mark.size()))) {
        return std::unexpected(LineRefusalKind::unrecognised_line);
    }
    return Cue::skipped;
}

Classification ClaspLines::detailed_statistics_line(std::string_view line) {
    if (starts_or_concludes(line)) {
        return std::unexpected(LineRefusalKind::unsupported_mode);
    }
    return Cue::skipped;
}

Cue ClaspLines::begin_answer(std::uint64_t number) noexcept {
    const std::optional<std::uint64_t> last = std::exchange(last_answer_number_, number);
    stage_ = Stage::entry_line;
    if (last && number <= *last) {
        return Cue::settled_answers_follow;
    }
    return Cue::answer_begins;
}

bool ClaspLines::starts_or_concludes(std::string_view line) noexcept {
    return line.starts_with(reading_prefix) || line == solving_line ||
           line.starts_with(clingo_family::answer_prefix) || line.starts_with(update_prefix) ||
           conclusion_of(line).has_value();
}

} // namespace mkatoms
