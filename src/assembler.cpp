#include "mkatoms/assembler.hpp"

#include "entry_reading.hpp"
#include "mkatoms/answer_set.hpp"
#include "mkatoms/cost.hpp"
#include "mkatoms/entry.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"

#include <compare>
#include <cstdint>
#include <expected>
#include <optional>
#include <utility>
#include <variant>

namespace mkatoms {

namespace {

// The effect of an event on assembly: none, or the failure that stops it.
using Step = std::expected<void, AssemblyFailure>;

// A visitor made of the overloads of several callables.
template <typename... Callables> struct Overloaded : Callables... {
    using Callables::operator()...;
};

// Makes a visitor of the callables it is given.
template <typename... Callables> Overloaded(Callables...) -> Overloaded<Callables...>;

// Returns the failure that refuses a transcript for a kind.
std::unexpected<AssemblyFailure> refused(RefusalKind kind) {
    return std::unexpected<AssemblyFailure>{kind};
}

// Returns a refusal of the transcript as the failure that stops assembly.
AssemblyFailure as_failure(RefusalKind kind) { return AssemblyFailure{kind}; }

// Whether an event extends an answer set whose entry line was read.
bool extends_answer(const Event &event) noexcept {
    return std::holds_alternative<event::AssignmentsFollow>(event) ||
           std::holds_alternative<event::Assignments>(event) ||
           std::holds_alternative<event::CostReported>(event);
}

// Refuses an entry line whose entries are not well formed.
Step validate_entries(const event::Entries &entries) {
    return read_entries(entries.line, entries.separator, [](const Entry & /*entry*/) {})
        .transform_error(as_failure);
}

} // namespace

AnswerSink::~AnswerSink() = default;

Assembler::Assembler(Selection selection, AnswerSink &sink) noexcept
    : selection_{selection}, sink_{&sink} {}

std::expected<void, AssemblyFailure> Assembler::consume(const Event &event) {
    if (!in_place(event)) {
        return refused(RefusalKind::unrecognised_line);
    }
    return std::visit(
        Overloaded{
            [](const event::Preamble &) -> Step { return {}; },
            [](const event::Ignorable &) -> Step { return {}; },
            [this](const event::AnswerBegins &) { return begin_answer(); },
            [this](const event::SettledAnswersFollow &) { return begin_settled_answers(); },
            [this](const event::Entries &entries) { return take_entry_line(entries); },
            [this](const event::AssignmentsFollow &) -> Step {
                position_ = Position::assignment_line;
                return {};
            },
            [this](const event::Assignments &assignments) {
                return take_assignment_line(assignments);
            },
            [this](const event::CostReported &cost_reported) {
                return take_cost(cost_reported.cost);
            },
            [this](const event::OptimumProven &) { return prove_optimum(); },
            [this](const event::Satisfiable &) {
                return complete_open().and_then(
                    [this] { return conclude(Conclusion::satisfiable); });
            },
            [this](const event::Unsatisfiable &) {
                return complete_open().and_then(
                    [this] { return conclude(Conclusion::unsatisfiable); });
            },
            [this](const event::Unknown &) {
                return complete_open().and_then([this] { return conclude(Conclusion::unknown); });
            },
            [this](const event::SearchExhausted &) { return exhaust_search(); },
            [this](const event::SearchStoppedAtLimit &) { return complete_open(); },
            [this](const event::SearchCutShort &) {
                return complete_open().transform([this] { search_ = Search::cut_short; });
            },
            [this](const event::OptimisationReported &) {
                return complete_open().and_then([this] { return require_costs(); });
            },
            [this](const event::Postamble &) { return complete_open(); },
        },
        event);
}

std::expected<Outcome, AssemblyFailure> Assembler::finish() {
    return complete_open().and_then([this] {
        const Status run_status = status();
        return release_candidate().transform(
            [this, run_status] { return Outcome{run_status, emitted_}; });
    });
}

bool Assembler::in_place(const Event &event) const noexcept {
    switch (position_) {
    case Position::none:
        return !extends_answer(event);
    case Position::entry_line:
        return std::holds_alternative<event::Entries>(event);
    case Position::assignment_line:
        return std::holds_alternative<event::Assignments>(event);
    case Position::entries_read:
        return !std::holds_alternative<event::Assignments>(event);
    }
    std::unreachable();
}

bool Assembler::awaits_line() const noexcept {
    return position_ == Position::entry_line || position_ == Position::assignment_line;
}

std::expected<void, AssemblyFailure> Assembler::begin_answer() {
    return complete_open().transform([this] { open(Opened::by_header); });
}

std::expected<void, AssemblyFailure> Assembler::begin_settled_answers() {
    return complete_open().transform([this] {
        settling_ = Settling::begun;
        open(Opened::by_header);
    });
}

void Assembler::open(Opened opened) noexcept {
    open_answer_.clear();
    position_ = Position::entry_line;
    opened_ = opened;
    reported_ = Reported::answer_sets;
}

std::expected<void, AssemblyFailure> Assembler::take_entry_line(const event::Entries &entries) {
    if (position_ == Position::entry_line) {
        return keep_entries(entries);
    }
    return validate_entries(entries)
        .and_then([this] { return complete_open(); })
        .and_then([this, &entries] {
            open(Opened::by_entry_line);
            return keep_entries(entries);
        });
}

std::expected<void, AssemblyFailure> Assembler::keep_entries(const event::Entries &entries) {
    return open_answer_.assign_entries(entries.line, entries.separator)
        .transform([this] { position_ = Position::entries_read; })
        .transform_error(as_failure);
}

std::expected<void, AssemblyFailure>
Assembler::take_assignment_line(const event::Assignments &assignments) {
    return open_answer_.assign_assignments(assignments.line)
        .transform([this] { position_ = Position::entries_read; })
        .transform_error(as_failure);
}

std::expected<void, AssemblyFailure> Assembler::take_cost(const Cost &cost) {
    if (selection_ == Selection::optimal && open_answer_.cost().has_value()) {
        return refused(RefusalKind::unsupported_mode);
    }
    open_answer_.assign_cost(cost);
    costs_ = Costs::reported;
    return {};
}

std::expected<void, AssemblyFailure> Assembler::conclude(Conclusion conclusion) {
    const bool satisfiable =
        conclusion == Conclusion::satisfiable || conclusion == Conclusion::optimum_proven;
    if (satisfiable && reported_ == Reported::no_answer_set) {
        return refused(RefusalKind::unsupported_mode);
    }
    conclusion_ = conclusion;
    return {};
}

std::expected<void, AssemblyFailure> Assembler::prove_optimum() {
    return complete_open()
        .and_then(
            [this] { return conclusion_ == Conclusion::none ? conclude_with_optimum() : Step{}; })
        .and_then([this] { return prove(); });
}

std::expected<void, AssemblyFailure> Assembler::conclude_with_optimum() {
    return require_costs().and_then([this] { return conclude(Conclusion::optimum_proven); });
}

std::expected<void, AssemblyFailure> Assembler::exhaust_search() {
    return complete_open().and_then(
        [this] { return conclusion_ == Conclusion::satisfiable ? prove() : Step{}; });
}

std::expected<void, AssemblyFailure> Assembler::require_costs() const {
    if (selection_ == Selection::optimal && costs_ == Costs::unreported) {
        return refused(RefusalKind::unsupported_mode);
    }
    return {};
}

std::expected<void, AssemblyFailure> Assembler::complete_open() {
    if (position_ != Position::entries_read) {
        return {};
    }
    position_ = Position::none;
    if (selection_ == Selection::every_reported) {
        return emit(open_answer_);
    }
    return select(standing_of(open_answer_));
}

Assembler::Standing Assembler::standing_of(const AnswerSet &answer_set) const noexcept {
    const bool costed = answer_set.cost().has_value();
    if (settling_ == Settling::begun || (!costed && costs_ == Costs::reported)) {
        return Standing::settled;
    }
    return costed ? Standing::with_cost : Standing::without_cost;
}

std::expected<void, AssemblyFailure> Assembler::select(Standing standing) {
    switch (standing) {
    case Standing::without_cost:
        return emit(open_answer_);
    case Standing::settled:
        return emit_settled();
    case Standing::with_cost:
        return take_candidate();
    }
    std::unreachable();
}

std::expected<void, AssemblyFailure> Assembler::emit_settled() {
    return admit_settled_cost().and_then([this] {
        candidacy_ = Candidacy::none;
        settled_ = Settled::emitted;
        return emit(open_answer_);
    });
}

std::expected<void, AssemblyFailure> Assembler::admit_settled_cost() {
    const std::optional<Cost> &cost = open_answer_.cost();
    if (!cost) {
        return {};
    }
    return compare_with_best(*cost).transform(
        [this, &cost](Comparison comparison) { keep_if_best(*cost, comparison); });
}

std::expected<void, AssemblyFailure> Assembler::take_candidate() {
    const Cost &cost = *open_answer_.cost();
    return compare_with_best(cost).and_then([this, &cost](Comparison comparison) -> Step {
        if (comparison == Comparison::equal && opened_ == Opened::by_header) {
            return emit_another_optimum();
        }
        keep_if_best(cost, comparison);
        std::swap(open_answer_, candidate_);
        candidacy_ = Candidacy::pending;
        return {};
    });
}

std::expected<void, AssemblyFailure> Assembler::emit_another_optimum() {
    settling_ = Settling::begun;
    settled_ = Settled::emitted;
    return release_candidate().and_then([this] { return emit(open_answer_); });
}

std::expected<Assembler::Comparison, AssemblyFailure>
Assembler::compare_with_best(const Cost &cost) const {
    if (!best_cost_) {
        return Comparison::first;
    }
    if (!cost.same_shape(*best_cost_)) {
        return refused(RefusalKind::cost_shape_changed);
    }
    const std::partial_ordering order = cost <=> *best_cost_;
    if (std::is_gt(order)) {
        return refused(RefusalKind::cost_worsened);
    }
    if (std::is_eq(order)) {
        return Comparison::equal;
    }
    if (settled_ == Settled::emitted) {
        return refused(RefusalKind::better_after_settled);
    }
    return Comparison::better;
}

void Assembler::keep_if_best(const Cost &cost, Comparison comparison) {
    if (comparison == Comparison::first || comparison == Comparison::better) {
        best_cost_ = cost;
    }
}

std::expected<void, AssemblyFailure> Assembler::prove() {
    optimality_ = Optimality::proven;
    return release_candidate();
}

std::expected<void, AssemblyFailure> Assembler::release_candidate() {
    if (candidacy_ == Candidacy::none) {
        return {};
    }
    candidacy_ = Candidacy::none;
    return emit(candidate_);
}

std::expected<void, AssemblyFailure> Assembler::emit(const AnswerSet &answer_set) {
    return sink_->accept(answer_set).transform([this] { ++emitted_; });
}

Status Assembler::status() const noexcept {
    if (awaits_line()) {
        return Status::truncated;
    }
    if (conclusion_ == Conclusion::unknown) {
        return Status::unknown;
    }
    if (search_ == Search::cut_short) {
        return Status::cut_short;
    }
    if (conclusion_ == Conclusion::none) {
        return Status::no_conclusion;
    }
    if (costs_ == Costs::reported && optimality_ == Optimality::unproven) {
        return Status::optimality_unproven;
    }
    return Status::conclusive;
}

} // namespace mkatoms
