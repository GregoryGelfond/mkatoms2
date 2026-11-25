#include "mkatoms/view.hpp"

#include "mkatoms/answer_set.hpp"
#include "mkatoms/assignment.hpp"
#include "mkatoms/entry.hpp"
#include "mkatoms/refusal.hpp"

#include <algorithm>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>

namespace mkatoms {

namespace {

// The marker that ends an answer set in the plain form.
constexpr std::string_view plain_marker = "::endmodel\n";

// The marker that ends an answer set in the facts form.
constexpr std::string_view facts_marker = "%%endmodel\n";

// The line that states that a run has no answer sets, in the plain form.
constexpr std::string_view plain_no_models = "*** no models found.\n";

// The line that states that a run has no answer sets, in the facts form.
constexpr std::string_view facts_no_models = "%*** no models found.\n";

// Whether an answer set holds a shown term.
bool holds_shown_term(const AnswerSet &answer_set) {
    return std::ranges::any_of(answer_set.entries(),
                               [](Entry entry) { return entry.kind == EntryKind::shown_term; });
}

// Whether a view writes the entries themselves as facts, which a shown term cannot be.
bool writes_entries_as_facts(const ViewOptions &options) noexcept {
    return options.form == Form::facts && options.wrapping == Wrapping::none;
}

// Returns what a view writes before each entry of an answer set: the opening of holds_in(E,K)
// under the meta-model.
std::string_view opening_of(const ViewOptions &options) noexcept {
    return options.wrapping == Wrapping::meta_model ? std::string_view{"holds_in("}
                                                    : std::string_view{};
}

// Returns what a view writes after each entry of the k-th answer set: the closing of holds_in(E,K)
// under the meta-model, a period for facts, and the end of the line.
std::string closing_of(std::uint64_t k, const ViewOptions &options) {
    std::string closing;
    if (options.wrapping == Wrapping::meta_model) {
        closing += ',';
        closing += std::to_string(k);
        closing += ')';
    }
    if (options.form == Form::facts) {
        closing += '.';
    }
    closing += '\n';
    return closing;
}

// Returns the marker that a view writes after each answer set, if it writes one: none under the
// meta-model without facts.
std::optional<std::string_view> marker_of(const ViewOptions &options) noexcept {
    if (options.marker == Marker::omitted ||
        (options.wrapping == Wrapping::meta_model && options.form == Form::plain)) {
        return std::nullopt;
    }
    return options.form == Form::facts ? facts_marker : plain_marker;
}

// Appends an entry's term: under the meta-model of facts, a negated atom -p is written neg(p).
void append_entry(Entry entry, const ViewOptions &options, std::string &out) {
    if (entry.kind == EntryKind::negated_atom && options.wrapping == Wrapping::meta_model &&
        options.form == Form::facts) {
        out += "neg(";
        out += entry.text.substr(1);
        out += ')';
        return;
    }
    out += entry.text;
}

// Appends an assignment as the atom clingcon_assignment(V,N).
void append_assignment(Assignment assignment, std::string &out) {
    out += "clingcon_assignment(";
    out += assignment.variable;
    out += ',';
    out += assignment.value;
    out += ')';
}

} // namespace

std::expected<void, RefusalKind> render(const AnswerSet &answer_set, std::uint64_t k,
                                        const ViewOptions &options, std::string &out) {
    if (writes_entries_as_facts(options) && holds_shown_term(answer_set)) {
        return std::unexpected(RefusalKind::shown_term_as_fact);
    }
    const std::string_view opening = opening_of(options);
    const std::string closing = closing_of(k, options);
    for (const Entry entry : answer_set.entries()) {
        out += opening;
        append_entry(entry, options, out);
        out += closing;
    }
    for (const Assignment assignment : answer_set.assignments()) {
        out += opening;
        append_assignment(assignment, out);
        out += closing;
    }
    if (const std::optional<std::string_view> marker = marker_of(options)) {
        out += *marker;
    }
    return {};
}

void render_no_models(const ViewOptions &options, std::string &out) {
    out += options.form == Form::facts ? facts_no_models : plain_no_models;
}

} // namespace mkatoms
