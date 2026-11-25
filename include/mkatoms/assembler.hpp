#ifndef MKATOMS_ASSEMBLER_HPP
#define MKATOMS_ASSEMBLER_HPP

#include "mkatoms/answer_set.hpp"
#include "mkatoms/cost.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/io.hpp"
#include "mkatoms/lifetime.hpp"
#include "mkatoms/refusal.hpp"

#include <cstdint>
#include <expected>
#include <optional>
#include <variant>

namespace mkatoms {

// Which answer sets are emitted: the optimal ones, or every one the solver reported.
enum class Selection : std::uint8_t { optimal, every_reported };

// What a transcript establishes about its run.
enum class Status : std::uint8_t {
    conclusive,          // the solver stated its conclusion, and proved any optimum it reported
    no_conclusion,       // the transcript ends without a conclusion
    unknown,             // the solver stated that it reached no conclusion
    truncated,           // the transcript ends inside an answer set's lines
    cut_short,           // the search stopped before completing, short of any requested limit
    optimality_unproven, // costs were reported, and no proof of optimality came
};

// A run's status and the number of answer sets emitted from it.
struct Outcome {
    Status status;
    std::uint64_t emitted;

    friend bool operator==(const Outcome &, const Outcome &) = default;
};

// Why assembly stopped: a refusal of the line being read, a refusal of a term that an emitted
// answer set's view cannot write, or a failure to write what was emitted.
using AssemblyFailure = std::variant<LineRefusalKind, TermRefusal, IoFailure>;

// Takes each answer set that an assembler emits.
class AnswerSink {
  public:
    virtual ~AnswerSink();

    // Takes an emitted answer set, which it may view only during the call.
    [[nodiscard]] virtual std::expected<void, AssemblyFailure>
    accept(const AnswerSet &answer_set) = 0;
};

// Turns a transcript's events into answer sets, emits those its selection keeps, and states the
// run's status. Once consume or finish has failed, neither is called again.
class Assembler {
  public:
    // Assembles answer sets for a sink, emitting those that a selection keeps.
    Assembler(Selection selection, AnswerSink &sink MKATOMS_LIFETIME_BOUND) noexcept;

    // Takes in the event of the transcript's next line, emitting answer sets as soon as allowed.
    [[nodiscard]] std::expected<void, AssemblyFailure> consume(const Event &event);

    // Ends the transcript: emits the candidate still pending and returns the run's outcome.
    [[nodiscard]] std::expected<Outcome, AssemblyFailure> finish();

  private:
    // Where the open answer set stands in its lines.
    enum class Position : std::uint8_t {
        none,            // no answer set is open
        entry_line,      // after its header, whose entry line comes next
        assignment_line, // after its assignment header, whose assignment line comes next
        entries_read,    // after its entry line, which its assignments and cost may follow
    };

    // The rules that a completed answer set falls under.
    enum class Standing : std::uint8_t {
        without_cost, // not settled, without a cost, and no cost was reported before it
        settled,      // settled, with or without a cost
        with_cost,    // not settled, with a cost
    };

    // How the open answer set began: with an answer header, with the header of the first settled
    // answer set, or with its entry line alone.
    enum class Opened : std::uint8_t { by_header, by_first_settled_header, by_entry_line };

    // How an admitted cost compares with the best cost so far.
    enum class Comparison : std::uint8_t { first, better, equal };

    // What the solver concluded, if it concluded.
    enum class Conclusion : std::uint8_t {
        none,
        satisfiable,
        unsatisfiable,
        optimum_proven,
        unknown,
    };

    // Whether the run has reported a cost.
    enum class Costs : std::uint8_t { unreported, reported };

    // Whether the run has reported an answer set.
    enum class Reported : std::uint8_t { no_answer_set, answer_sets };

    // Whether a settled answer set has been emitted.
    enum class Settled : std::uint8_t { none_emitted, emitted };

    // Whether a candidate is pending: held, and not yet emitted.
    enum class Candidacy : std::uint8_t { none, pending };

    // Whether a proof of optimality has come.
    enum class Optimality : std::uint8_t { unproven, proven };

    // Whether the statistics show that the search was cut short.
    enum class Search : std::uint8_t { not_cut_short, cut_short };

    // Whether an event may come where the open answer set stands.
    [[nodiscard]] bool in_place(const Event &event) const noexcept;

    // Whether the open answer set awaits a line that the protocol fixes.
    [[nodiscard]] bool awaits_line() const noexcept;

    // Completes the open answer set, then opens the next, whose entry line comes next.
    std::expected<void, AssemblyFailure> begin_answer();

    // Completes the open answer set, then opens the first settled one.
    std::expected<void, AssemblyFailure> begin_settled_answers();

    // Opens an answer set, begun by a header or by its entry line, whose entry line comes next.
    void open(Opened opened) noexcept;

    // Copies an entry line into the answer set it belongs to, opening one if no header did.
    std::expected<void, AssemblyFailure> take_entry_line(const event::Entries &entries);

    // Copies an entry line into the open answer set.
    std::expected<void, AssemblyFailure> keep_entries(const event::Entries &entries);

    // Copies an assignment line into the open answer set.
    std::expected<void, AssemblyFailure>
    take_assignment_line(const event::Assignments &assignments);

    // Gives the open answer set its cost; the optimal selection refuses a second.
    std::expected<void, AssemblyFailure> take_cost(const Cost &cost);

    // Records the solver's conclusion, refusing a satisfiable one that no answer set preceded.
    std::expected<void, AssemblyFailure> conclude(Conclusion conclusion);

    // Takes in the solver's statement that it proved the optimum.
    std::expected<void, AssemblyFailure> prove_optimum();

    // Concludes the run with its optimum proven; the optimal selection refuses it without a cost.
    std::expected<void, AssemblyFailure> conclude_with_optimum();

    // Takes in a statistic that the search completed, a proof after a satisfiable conclusion.
    std::expected<void, AssemblyFailure> exhaust_search();

    // Refuses, under the optimal selection, a statement of optimisation in a run without costs.
    [[nodiscard]] std::expected<void, AssemblyFailure> require_costs() const;

    // Refuses, under the optimal selection, a run that did not optimise its costs.
    [[nodiscard]] std::expected<void, AssemblyFailure> refuse_unoptimised_costs() const;

    // Completes the open answer set, if its entry line was read, and applies the selection to it.
    std::expected<void, AssemblyFailure> complete_open();

    // Returns the rules that a completed answer set falls under.
    [[nodiscard]] Standing standing_of(const AnswerSet &answer_set) const noexcept;

    // Applies the optimal selection's rules to the completed answer set.
    std::expected<void, AssemblyFailure> select(Standing standing);

    // Emits the completed answer set, which is settled, once its cost is admitted.
    std::expected<void, AssemblyFailure> emit_settled();

    // Admits the settled answer set's cost, if it has one, unless the best so far rules it out.
    std::expected<void, AssemblyFailure> admit_settled_cost();

    // Makes the completed answer set the candidate, unless its cost is refused or it is another
    // optimum.
    std::expected<void, AssemblyFailure> take_candidate();

    // Emits the pending candidate and then the completed answer set, another optimum, both as
    // settled answer sets.
    std::expected<void, AssemblyFailure> emit_another_optimum();

    // Returns how a cost compares with the best so far, refusing one of another shape, a worse one,
    // or one better than settled answer sets already emitted.
    [[nodiscard]] std::expected<Comparison, AssemblyFailure>
    compare_with_best(const Cost &cost) const;

    // Keeps a cost as the best so far if it is the first or better.
    void keep_if_best(const Cost &cost, Comparison comparison);

    // Records a proof of optimality, which emits the pending candidate.
    std::expected<void, AssemblyFailure> prove();

    // Emits the pending candidate, if there is one.
    std::expected<void, AssemblyFailure> release_candidate();

    // Emits an answer set to the sink.
    std::expected<void, AssemblyFailure> emit(const AnswerSet &answer_set);

    // Returns the run's status: the first of its conditions that holds.
    [[nodiscard]] Status status() const noexcept;

    Selection selection_;
    AnswerSink *sink_; // never null

    AnswerSet open_answer_;
    Position position_ = Position::none;
    Opened opened_ = Opened::by_header;
    AnswerSet candidate_;
    Candidacy candidacy_ = Candidacy::none;
    std::optional<Cost> best_cost_;

    Costs costs_ = Costs::unreported;
    Reported reported_ = Reported::no_answer_set;
    Settled settled_ = Settled::none_emitted;
    Optimality optimality_ = Optimality::unproven;
    Conclusion conclusion_ = Conclusion::none;
    Search search_ = Search::not_cut_short;
    std::uint64_t emitted_ = 0;
};

} // namespace mkatoms

#endif // MKATOMS_ASSEMBLER_HPP
