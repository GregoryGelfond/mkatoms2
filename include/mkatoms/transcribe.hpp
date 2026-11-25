#ifndef MKATOMS_TRANSCRIBE_HPP
#define MKATOMS_TRANSCRIBE_HPP

#include "mkatoms/assembler.hpp"
#include "mkatoms/io.hpp"
#include "mkatoms/refusal.hpp"
#include "mkatoms/solver.hpp"
#include "mkatoms/view.hpp"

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

// What a transcription establishes: the run's outcome, and the solver whose classifier read the
// transcript, which none did if the transcript has no non-blank line.
struct Report {
    Outcome outcome;
    std::optional<Solver> solver;

    friend bool operator==(const Report &, const Report &) = default;
};

// Reads a transcript from input and writes the answer sets that options select to output, as
// their view writes them; returns the run's report, or the failure that stopped it.
[[nodiscard]] std::expected<Report, Failure> transcribe(ByteSource &input, ByteSink &output,
                                                        const Options &options);

} // namespace mkatoms

#endif // MKATOMS_TRANSCRIBE_HPP
