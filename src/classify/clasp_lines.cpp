#include "clasp_lines.hpp"

#include "mkatoms/cost.hpp"
#include "mkatoms/entry.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>

namespace mkatoms {

namespace {

// The text between a clasp-based solver's name and its version in its banner.
constexpr std::string_view version_mark = " version ";

// The start of the line that names the input.
constexpr std::string_view reading_prefix = "Reading from ";

// The line that starts a solve call.
constexpr std::string_view solving_line = "Solving...";

// The start of an answer header.
constexpr std::string_view answer_prefix = "Answer: ";

// The start of the header of an updated answer set.
constexpr std::string_view update_prefix = "Update: ";

// The start of the time that may end an answer header.
constexpr std::string_view time_prefix = " (Time: ";

// The end of the time that may end an answer header.
constexpr char time_suffix = ')';

// The start of a cost line.
constexpr std::string_view cost_prefix = "Optimization: ";

// The start of a line reporting the bounds of core-guided optimisation.
constexpr std::string_view progression_prefix = "Progression : ";

// The start of a line reporting consequences.
constexpr std::string_view consequences_prefix = "Consequences: ";

// The text between a statistic's key and its value.
constexpr std::string_view statistic_separator = ": ";

// The mark after a model count when more models may exist.
constexpr char more_models_mark = '+';

// A statistic: its key, without the spaces that pad it, and its value.
struct Statistic {
    std::string_view key;
    std::string_view value;
};

// What a summary statistic means for the run.
enum class Meaning : std::uint8_t { search_cut_short, model_count, optimisation, consequence_mode };

// A key of the summary and what its statistic means for the run.
struct MeaningfulKey {
    std::string_view key;
    Meaning meaning;
};

// The keys of the summary statistics that change the run's meaning.
constexpr std::array meaningful_keys{
    MeaningfulKey{"INTERRUPTED", Meaning::search_cut_short},
    MeaningfulKey{"TIME LIMIT", Meaning::search_cut_short},
    MeaningfulKey{"Models", Meaning::model_count},
    MeaningfulKey{"Optimum", Meaning::optimisation},
    MeaningfulKey{"Optimal", Meaning::optimisation},
    MeaningfulKey{"Optimization", Meaning::optimisation},
    MeaningfulKey{"Brave", Meaning::consequence_mode},
    MeaningfulKey{"Cautious", Meaning::consequence_mode},
    MeaningfulKey{"Consequences", Meaning::consequence_mode},
};

// Returns text without the spaces around it.
std::string_view trimmed(std::string_view text) {
    const std::size_t first = text.find_first_not_of(' ');
    if (first == std::string_view::npos) {
        return {};
    }
    return text.substr(first, text.find_last_not_of(' ') - first + 1);
}

// Returns the statistic a line states, if it has the shape key : value.
std::optional<Statistic> statistic_of(std::string_view line) {
    const std::size_t separator = line.find(statistic_separator);
    if (separator == std::string_view::npos) {
        return std::nullopt;
    }
    const std::string_view key = trimmed(line.substr(0, separator));
    if (key.empty()) {
        return std::nullopt;
    }
    return Statistic{key, line.substr(separator + statistic_separator.size())};
}

// Returns what a summary statistic means for the run, if its key changes the run's meaning.
std::optional<Meaning> meaning_of(std::string_view key) {
    const auto found = std::ranges::find(meaningful_keys, key, &MeaningfulKey::key);
    if (found == meaningful_keys.end()) {
        return std::nullopt;
    }
    return found->meaning;
}

// Returns the decimal number that text spells, if it spells one that fits in 64 bits.
std::optional<std::uint64_t> decimal(std::string_view text) {
    std::uint64_t value{};
    const auto [end, error] =
        std::from_chars(std::to_address(text.begin()), std::to_address(text.end()), value);
    if (error != std::errc{} || end != std::to_address(text.end())) {
        return std::nullopt;
    }
    return value;
}

// Returns the event a model count gives: N exhausted the search, and N+ stopped at its limit.
std::expected<Event, RefusalKind> model_count(std::string_view count) {
    if (decimal(count)) {
        return event::SearchExhausted{};
    }
    if (count.ends_with(more_models_mark) && decimal(count.substr(0, count.size() - 1))) {
        return event::SearchStoppedAtLimit{};
    }
    return std::unexpected(RefusalKind::unrecognised_line);
}

// Returns the event a statistic of the summary gives.
std::expected<Event, RefusalKind> summary_statistic(const Statistic &statistic) {
    const std::optional<Meaning> meaning = meaning_of(statistic.key);
    if (!meaning) {
        return event::Postamble{};
    }
    switch (*meaning) {
    case Meaning::search_cut_short:
        return event::SearchCutShort{};
    case Meaning::model_count:
        return model_count(statistic.value);
    case Meaning::optimisation:
        return event::OptimisationReported{};
    case Meaning::consequence_mode:
        return std::unexpected(RefusalKind::unsupported_mode);
    }
    std::unreachable();
}

// Returns the conclusion that a status word states, if the line is one.
std::optional<Event> conclusion_of(std::string_view line) {
    if (line == "SATISFIABLE") {
        return event::Satisfiable{};
    }
    if (line == "UNSATISFIABLE") {
        return event::Unsatisfiable{};
    }
    if (line == "OPTIMUM FOUND") {
        return event::OptimumProven{};
    }
    if (line == "UNKNOWN") {
        return event::Unknown{};
    }
    return std::nullopt;
}

// Returns the number of an answer header, Answer: N or Answer: N (Time: …), if the line is one.
std::optional<std::uint64_t> answer_number(std::string_view line) {
    if (!line.starts_with(answer_prefix)) {
        return std::nullopt;
    }
    std::string_view number = line.substr(answer_prefix.size());
    if (const std::size_t time = number.find(time_prefix); time != std::string_view::npos) {
        if (!number.ends_with(time_suffix)) {
            return std::nullopt;
        }
        number = number.substr(0, time);
    }
    return decimal(number);
}

} // namespace

bool is_clasp_banner(std::string_view line, std::string_view program) noexcept {
    return line.starts_with(program) && line.substr(program.size()).starts_with(version_mark);
}

ClaspLines::ClaspLines(std::string_view program) noexcept : program_{program} {}

std::expected<Event, RefusalKind> ClaspLines::classify(std::string_view line) {
    switch (stage_) {
    case Stage::preamble:
        return preamble_line(line);
    case Stage::protocol:
        return protocol_line(line);
    case Stage::entry_line:
        return entry_line(line);
    case Stage::answer:
        return answer_line(line);
    case Stage::postamble:
        return postamble_line(line);
    case Stage::detailed_statistics:
        return detailed_statistics_line(line);
    }
    std::unreachable();
}

std::optional<Event> ClaspLines::finish() const noexcept { return std::nullopt; }

std::expected<Event, RefusalKind> ClaspLines::preamble_line(std::string_view line) {
    if (line == solving_line) {
        stage_ = Stage::protocol;
        return event::Preamble{};
    }
    if (line.empty() || line.starts_with(reading_prefix) || is_clasp_banner(line, program_)) {
        return event::Preamble{};
    }
    return opening_line(line);
}

std::expected<Event, RefusalKind> ClaspLines::protocol_line(std::string_view line) {
    if (line.starts_with(progression_prefix)) {
        return event::Ignorable{};
    }
    if (line == solving_line || line.starts_with(consequences_prefix)) {
        return std::unexpected(RefusalKind::unsupported_mode);
    }
    return opening_line(line);
}

Event ClaspLines::entry_line(std::string_view line) noexcept {
    stage_ = Stage::answer;
    return event::Entries{line, Separator::space};
}

std::expected<Event, RefusalKind> ClaspLines::answer_line(std::string_view line) {
    if (!line.starts_with(cost_prefix)) {
        stage_ = Stage::protocol;
        return protocol_line(line);
    }
    std::expected<Cost, RefusalKind> cost = Cost::positional(line.substr(cost_prefix.size()));
    if (!cost) {
        return std::unexpected(cost.error());
    }
    stage_ = Stage::protocol;
    return event::CostReported{*std::move(cost)};
}

std::expected<Event, RefusalKind> ClaspLines::opening_line(std::string_view line) {
    if (const std::optional<std::uint64_t> number = answer_number(line)) {
        return begin_answer(*number);
    }
    if (line.starts_with(update_prefix)) {
        return std::unexpected(RefusalKind::unsupported_mode);
    }
    std::optional<Event> conclusion = conclusion_of(line);
    if (!conclusion) {
        return std::unexpected(RefusalKind::unrecognised_line);
    }
    stage_ = Stage::postamble;
    return *std::move(conclusion);
}

std::expected<Event, RefusalKind> ClaspLines::postamble_line(std::string_view line) {
    if (line.empty()) {
        return event::Postamble{};
    }
    if (starts_or_concludes(line)) {
        return std::unexpected(RefusalKind::unsupported_mode);
    }
    if (const std::optional<Statistic> statistic = statistic_of(line)) {
        return summary_statistic(*statistic);
    }
    stage_ = Stage::detailed_statistics;
    return event::Postamble{};
}

std::expected<Event, RefusalKind>
ClaspLines::detailed_statistics_line(std::string_view line) const {
    if (starts_or_concludes(line)) {
        return std::unexpected(RefusalKind::unsupported_mode);
    }
    return event::Postamble{};
}

Event ClaspLines::begin_answer(std::uint64_t number) noexcept {
    const std::optional<std::uint64_t> last = std::exchange(last_answer_number_, number);
    stage_ = Stage::entry_line;
    if (last && number <= *last) {
        return event::SettledAnswersFollow{};
    }
    return event::AnswerBegins{};
}

bool ClaspLines::starts_or_concludes(std::string_view line) const noexcept {
    return is_clasp_banner(line, program_) || line.starts_with(reading_prefix) ||
           line == solving_line || line.starts_with(answer_prefix) ||
           line.starts_with(update_prefix) || conclusion_of(line).has_value();
}

} // namespace mkatoms
