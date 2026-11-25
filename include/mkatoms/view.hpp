#ifndef MKATOMS_VIEW_HPP
#define MKATOMS_VIEW_HPP

#include "mkatoms/answer_set.hpp"
#include "mkatoms/refusal.hpp"

#include <cstdint>
#include <expected>
#include <string>

namespace mkatoms {

// How a view writes each entry: as the solver printed it, or as a fact.
enum class Form : std::uint8_t { plain, facts };

// Whether a view wraps each entry E of the K-th answer set as holds_in(E,K), the meta-model.
enum class Wrapping : std::uint8_t { none, meta_model };

// Whether a view ends each answer set with its marker.
enum class Marker : std::uint8_t { written, omitted };

// The choices that make a view.
struct ViewOptions {
    Form form = Form::plain;
    Wrapping wrapping = Wrapping::none;
    Marker marker = Marker::written;

    friend bool operator==(const ViewOptions &, const ViewOptions &) = default;
};

// Appends the lines of an answer set, the k-th emitted, as a view writes them; refuses the first
// shown term that the view would write as a fact, appending nothing.
[[nodiscard]] std::expected<void, TermRefusal> render(const AnswerSet &answer_set, std::uint64_t k,
                                                      const ViewOptions &options, std::string &out);

// Appends the line that states, in the form of a view, that a run has no answer sets.
void render_no_models(const ViewOptions &options, std::string &out);

} // namespace mkatoms

#endif // MKATOMS_VIEW_HPP
