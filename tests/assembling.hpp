#ifndef MKATOMS_TESTS_ASSEMBLING_HPP
#define MKATOMS_TESTS_ASSEMBLING_HPP

#include "mkatoms/answer_set.hpp"
#include "mkatoms/assembler.hpp"
#include "mkatoms/cost.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/lifetime.hpp"
#include "mkatoms/refusal.hpp"

#include <expected>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

// The events of a stretch of a transcript, in order.
using Events = std::vector<mkatoms::Event>;

// The entries of each emitted answer set, joined by spaces, in the order emitted.
using Texts = std::vector<std::string>;

// Returns a stretch of one event.
Events ev(mkatoms::Event event);

// Returns the event reporting a cost that was read, which must be well formed.
mkatoms::Event cost_reported(std::expected<mkatoms::Cost, mkatoms::RefusalKind> cost);

// Returns a clingo family answer set without a cost: its answer header and its entry line.
Events answer(std::string_view entries);

// Returns a clingo family answer set with its positional cost, such as "1 0".
Events answer(std::string_view entries, std::string_view weights);

// Returns a clingo family answer set with its positional cost that begins the settled ones.
Events settled(std::string_view entries, std::string_view weights);

// Returns a DLV family answer set without a cost: its brace line's entries.
Events brace(std::string_view entries);

// Returns a DLV family answer set with its levelled cost, such as "1@2 0@1".
Events brace(std::string_view entries, std::string_view pairs);

// Returns an answer set's entries, joined by spaces.
std::string entry_text(const mkatoms::AnswerSet &answer_set);

// Returns an answer set's assignments, each written x=1, joined by spaces.
std::string assignment_text(const mkatoms::AnswerSet &answer_set);

// Returns the failure that refuses a transcript for a kind.
std::unexpected<mkatoms::AssemblyFailure> refused(mkatoms::RefusalKind kind);

// Records the entries and the assignments of each answer set it accepts.
class RecordingSink final : public mkatoms::AnswerSink {
  public:
    // Records an answer set's entries and assignments.
    [[nodiscard]] std::expected<void, mkatoms::AssemblyFailure>
    accept(const mkatoms::AnswerSet &answer_set) override;

    // Returns the entries of each answer set accepted.
    [[nodiscard]] const Texts &texts() const noexcept MKATOMS_LIFETIME_BOUND;

    // Returns the assignments of each answer set accepted.
    [[nodiscard]] const Texts &assignment_texts() const noexcept MKATOMS_LIFETIME_BOUND;

  private:
    Texts texts_;
    Texts assignment_texts_;
};

// Consumes events in order, then finishes, stopping at the first failure.
template <std::ranges::input_range EventRange>
std::expected<mkatoms::Outcome, mkatoms::AssemblyFailure> assemble(mkatoms::Assembler &assembler,
                                                                   EventRange &&events) {
    for (const mkatoms::Event &event : events) {
        const std::expected<void, mkatoms::AssemblyFailure> consumed = assembler.consume(event);
        if (!consumed) {
            return std::unexpected(consumed.error());
        }
    }
    return assembler.finish();
}

#endif // MKATOMS_TESTS_ASSEMBLING_HPP
