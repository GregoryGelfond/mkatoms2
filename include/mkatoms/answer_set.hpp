#ifndef MKATOMS_ANSWER_SET_HPP
#define MKATOMS_ANSWER_SET_HPP

#include "mkatoms/assignment.hpp"
#include "mkatoms/cost.hpp"
#include "mkatoms/entry.hpp"
#include "mkatoms/lifetime.hpp"
#include "mkatoms/refusal.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

namespace mkatoms {

// An answer set: its entries, the assignments its solver printed, and its cost where reported.
class AnswerSet {
  public:
    // Removes every entry and assignment, and the cost.
    void clear() noexcept;

    // Replaces the entries with those of an entry line; a refusal leaves none.
    [[nodiscard]] std::expected<void, LineRefusalKind> assign_entries(std::string_view line,
                                                                      Separator separator);

    // Replaces the assignments with those of an assignment line; a refusal leaves none.
    [[nodiscard]] std::expected<void, LineRefusalKind> assign_assignments(std::string_view line);

    // Replaces the cost.
    void assign_cost(Cost cost);

#ifdef __clang__
#if __has_warning("-Wlifetime-safety-lifetimebound-violation")
#pragma clang diagnostic push
    // clang cannot trace a std::ranges::transform_view back to its object, so it reports a false
    // violation here.
#pragma clang diagnostic ignored "-Wlifetime-safety-lifetimebound-violation"
#endif
#endif

    // Returns the entries in the order reported, referring to this answer set's storage.
    [[nodiscard]] auto entries() const MKATOMS_LIFETIME_BOUND {
        return entry_spans_ | std::views::transform([this](const EntrySpan &span) {
                   return Entry{.text = text_of(entry_line_, span.text), .kind = span.kind};
               });
    }

    // Returns the assignments in the order reported, referring to this answer set's storage.
    [[nodiscard]] auto assignments() const MKATOMS_LIFETIME_BOUND {
        return assignment_spans_ | std::views::transform([this](const AssignmentSpan &span) {
                   return Assignment{.variable = text_of(assignment_line_, span.variable),
                                     .value = text_of(assignment_line_, span.value)};
               });
    }

#ifdef __clang__
#if __has_warning("-Wlifetime-safety-lifetimebound-violation")
#pragma clang diagnostic pop
#endif
#endif

    // Returns the cost, if one was assigned.
    [[nodiscard]] const std::optional<Cost> &cost() const noexcept MKATOMS_LIFETIME_BOUND;

  private:
    // Where a text lies in a line this answer set owns.
    struct Span {
        std::size_t offset;
        std::size_t length;
    };

    // Where an entry lies in the entry line, and its kind.
    struct EntrySpan {
        Span text;
        EntryKind kind;
    };

    // Where an assignment's variable and value lie in the assignment line.
    struct AssignmentSpan {
        Span variable;
        Span value;
    };

    // Returns where part lies in line, the text it refers to.
    [[nodiscard]] static Span span_in(const std::string &line, std::string_view part) noexcept;

    // Returns the text that span covers in line.
    [[nodiscard]] static std::string_view text_of(const std::string &line, Span span) {
        return std::string_view{line} | std::views::drop(span.offset) |
               std::views::take(span.length);
    }

    std::string entry_line_;
    std::vector<EntrySpan> entry_spans_;
    std::string assignment_line_;
    std::vector<AssignmentSpan> assignment_spans_;
    std::optional<Cost> cost_;
};

} // namespace mkatoms

#endif // MKATOMS_ANSWER_SET_HPP
