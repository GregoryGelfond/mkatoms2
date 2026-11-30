#ifndef MKATOMS_TRANSCRIBE_HPP
#define MKATOMS_TRANSCRIBE_HPP

#include "assembler.hpp"
#include "classify/solvers.hpp"
#include "io.hpp"
#include "refusal.hpp"
#include "view.hpp"

#include <expected>
#include <optional>
#include <variant>

namespace mkatoms {

// How to transcribe: the solver, if one is named, the selection, and the view.
struct Options {
    std::optional<Solver> solver = std::nullopt;
    Selection selection = Selection::optimal;
    ViewOptions view = {};

    friend bool operator==(const Options &, const Options &) = default;
};

// Why transcription stopped: a refusal of the transcript, or a failure to read or write.
using Failure = std::variant<Refusal, IoFailure>;

// Reads a transcript from input and writes the answer sets that options select to output, as
// their view writes them; returns the run's outcome, or the failure that stopped it.
[[nodiscard]] std::expected<Outcome, Failure> transcribe(ByteSource &input, ByteSink &output,
                                                         const Options &options);

} // namespace mkatoms

#endif // MKATOMS_TRANSCRIBE_HPP
