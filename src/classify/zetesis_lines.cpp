#include "zetesis_lines.hpp"

#include "classification.hpp"
#include "clingo_family.hpp"
#include "entry.hpp"
#include "event.hpp"
#include "refusal.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <optional>
#include <ranges>
#include <string_view>
#include <utility>

namespace mkatoms {

namespace {

// The text before zetesis's version in its banner.
constexpr std::string_view banner_prefix = "zetesis ";

// The text after zetesis's version in its banner.
constexpr std::string_view version_end = " |";

// The start of the line that names the backend.
constexpr std::string_view backend_prefix = "Backend: ";

// The start of the status word of a search or a delivery that stopped before completing.
constexpr std::string_view incomplete_prefix = "INCOMPLETE: ";

// The start of the statement, after an incomplete status word, that the optimum was proved.
constexpr std::string_view optimum_proved_prefix = "Optimum proved; ";

// The start of the model count.
constexpr std::string_view models_prefix = "Models: ";

// The qualification of a model count that stopped at the answer limit.
constexpr std::string_view answer_limit_reached = " (answer limit reached)";

// The qualification of a model count whose search stopped before completing.
constexpr std::string_view search_incomplete = " (search incomplete)";

// The starts of the statistics that do not change the run's meaning.
constexpr auto skipped_prefixes = std::to_array<std::string_view>({"Time: ", "Publication: "});

// The start of the statistic stating how far a search whose delivery stopped got.
constexpr std::string_view coverage_prefix = "Search coverage: ";

// Whether a line is an answer header, Answer: N.
bool is_answer_header(std::string_view line) {
    return line.starts_with(clingo_family::answer_prefix) &&
           clingo_family::decimal(line | std::views::drop(clingo_family::answer_prefix.size()))
               .has_value();
}

// Returns the conclusion that a status word states, if the line is one.
std::optional<Cue> conclusion_of(std::string_view line) {
    if (line.starts_with(incomplete_prefix)) {
        return Cue::unknown;
    }
    return clingo_family::shared_conclusion(line);
}

// Returns the event a model count gives: N exhausted the search, N (answer limit reached) is
// skipped, and N (search incomplete) cut it short.
Classification model_count(std::string_view count) {
    const auto *const space = std::ranges::find(count, ' ');
    if (!clingo_family::decimal(std::string_view{count.begin(), space})) {
        return std::unexpected(LineRefusalKind::unrecognised_line);
    }
    if (space == count.end()) {
        return Cue::search_exhausted;
    }
    const std::string_view qualification{space, count.end()};
    if (qualification == answer_limit_reached) {
        return Cue::skipped;
    }
    if (qualification == search_incomplete) {
        return Cue::search_cut_short;
    }
    return std::unexpected(LineRefusalKind::unrecognised_line);
}

// Whether a line is a statistic that does not change the run's meaning.
bool is_skipped_statistic(std::string_view line) {
    return std::ranges::any_of(
        skipped_prefixes, [line](std::string_view prefix) { return line.starts_with(prefix); });
}

// Whether a line starts a run's preamble or an answer set, or states a conclusion.
bool starts_or_concludes(std::string_view line) {
    return line.starts_with(backend_prefix) || is_answer_header(line) ||
           conclusion_of(line).has_value();
}

} // namespace

bool is_zetesis_banner(std::string_view line) noexcept {
    if (!line.starts_with(banner_prefix)) {
        return false;
    }
    const std::string_view rest = line | std::views::drop(banner_prefix.size());
    const std::size_t version_length = rest.find(' ');
    return clingo_family::begins_with_version(rest) && version_length != std::string_view::npos &&
           (rest | std::views::drop(version_length)).starts_with(version_end);
}

Classification ZetesisLines::classify(std::string_view line) {
    switch (stage_) {
    case Stage::preamble:
        return preamble_line(line);
    case Stage::entry_line:
        return entry_line(line);
    case Stage::after_entries:
        return after_entries_line(line);
    case Stage::protocol:
        return protocol_line(line);
    case Stage::postamble:
        return postamble_line(line);
    case Stage::coverage_stated:
        return coverage_stated_line(line);
    }
    std::unreachable();
}

Classification ZetesisLines::preamble_line(std::string_view line) {
    return listed_event(line, Cue::settled_answers_follow).value_or(Cue::skipped);
}

Classification ZetesisLines::protocol_line(std::string_view line) {
    return listed_event(line, Cue::answer_begins)
        .value_or(std::unexpected(LineRefusalKind::unrecognised_line));
}

Event ZetesisLines::entry_line(std::string_view line) noexcept {
    stage_ = Stage::after_entries;
    return event::Entries{.line = line, .separator = Separator::space};
}

Classification ZetesisLines::after_entries_line(std::string_view line) {
    stage_ = Stage::protocol;
    if (!line.starts_with(clingo_family::cost_prefix)) {
        return protocol_line(line);
    }
    return clingo_family::reported_cost(line | std::views::drop(clingo_family::cost_prefix.size()));
}

std::optional<Classification> ZetesisLines::listed_event(std::string_view line, Cue header) {
    if (is_answer_header(line)) {
        stage_ = Stage::entry_line;
        return header;
    }
    if (line.starts_with(clingo_family::answer_prefix) ||
        line.starts_with(clingo_family::cost_prefix)) {
        return std::unexpected(LineRefusalKind::unrecognised_line);
    }
    return conclusion_event(line);
}

std::optional<Cue> ZetesisLines::conclusion_event(std::string_view line) {
    return conclusion_of(line).transform([this](Cue conclusion) {
        stage_ = conclusion == Cue::unknown ? Stage::coverage_stated : Stage::postamble;
        return conclusion;
    });
}

Classification ZetesisLines::postamble_line(std::string_view line) {
    if (line.starts_with(coverage_prefix)) {
        stage_ = Stage::coverage_stated;
        return Cue::skipped;
    }
    if (line.empty() || is_skipped_statistic(line)) {
        return Cue::skipped;
    }
    if (line.starts_with(models_prefix)) {
        return model_count(line | std::views::drop(models_prefix.size()));
    }
    if (starts_or_concludes(line)) {
        return std::unexpected(LineRefusalKind::unsupported_mode);
    }
    return std::unexpected(LineRefusalKind::unrecognised_line);
}

Classification ZetesisLines::coverage_stated_line(std::string_view line) {
    stage_ = Stage::postamble;
    if (line.starts_with(optimum_proved_prefix)) {
        return Cue::optimum_proven;
    }
    return postamble_line(line);
}

} // namespace mkatoms
