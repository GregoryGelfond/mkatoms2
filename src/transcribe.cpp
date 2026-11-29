#include "transcribe.hpp"

#include "answer_set.hpp"
#include "assembler.hpp"
#include "classify/classifier.hpp"
#include "classify/solver_table.hpp"
#include "event.hpp"
#include "io.hpp"
#include "lifetime.hpp"
#include "refusal.hpp"
#include "solver.hpp"
#include "view.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace mkatoms {

namespace {

// Returns the named solver, refusing a contradicting banner, else the one recognised, or refuses.
std::expected<Solver, LineRefusalKind> solver_for(std::string_view first_non_blank_line,
                                                  std::optional<Solver> named) {
    if (!named) {
        const std::optional<Solver> recognised = recognise(first_non_blank_line);
        if (!recognised) {
            return std::unexpected(LineRefusalKind::unrecognised_input);
        }
        return *recognised;
    }
    if (solver_of_banner(first_non_blank_line).value_or(*named) != *named) {
        return std::unexpected(LineRefusalKind::contradicting_banner);
    }
    return *named;
}

// Whether an outcome calls for the no-models line: a conclusive run that emitted no answer set.
bool calls_for_no_models(const Outcome &outcome) noexcept {
    return outcome.status == Status::conclusive && outcome.emitted == 0;
}

// Renders the answer sets an assembler emits, numbered from 1, writing each chunk that gathers.
class RenderingSink final : public AnswerSink {
  public:
    // Renders answer sets as a view writes them, for output.
    RenderingSink(ByteSink &output MKATOMS_LIFETIME_BOUND, const ViewOptions &view) noexcept
        : output_{&output}, view_{view} {}

    // Renders an emitted answer set, then writes the gathered bytes if they fill a chunk.
    [[nodiscard]] std::expected<void, AssemblyFailure>
    accept(const AnswerSet &answer_set) override {
        return render(answer_set, rendered_ + 1, view_, gathered_)
            .transform([this] { ++rendered_; })
            .transform_error(
                [](TermRefusal refusal) { return AssemblyFailure{std::move(refusal)}; })
            .and_then([this] { return write_full_chunk(); });
    }

    // Renders the line that states that the run has no answer sets.
    void render_no_models() { mkatoms::render_no_models(view_, gathered_); }

    // Writes the gathered bytes, if any, dropping them whether or not the write succeeds.
    [[nodiscard]] std::expected<void, IoFailure> flush() {
        if (gathered_.empty()) {
            return {};
        }
        std::expected<void, IoFailure> written = output_->write(gathered_);
        gathered_.clear();
        return written;
    }

  private:
    // Writes the gathered bytes if they fill a chunk.
    std::expected<void, AssemblyFailure> write_full_chunk() {
        if (gathered_.size() < io_chunk_bytes) {
            return {};
        }
        return flush().transform_error(
            [](const IoFailure &failure) { return AssemblyFailure{failure}; });
    }

    ByteSink *output_; // never null
    ViewOptions view_;
    std::string gathered_;       // rendered and not yet written
    std::uint64_t rendered_ = 0; // how many answer sets have been rendered
};

// Reads from a byte source, first writing the output rendered so far.
class FlushingSource final : public ByteSource {
  public:
    // Reads from source, first writing what sink has rendered.
    FlushingSource(ByteSource &source MKATOMS_LIFETIME_BOUND,
                   RenderingSink &sink MKATOMS_LIFETIME_BOUND) noexcept
        : source_{&source}, sink_{&sink} {}

    // Writes the output rendered so far, then reads from the source into buffer.
    [[nodiscard]] std::expected<std::size_t, IoFailure> read(std::span<char> buffer) override {
        return sink_->flush().and_then([this, buffer] { return source_->read(buffer); });
    }

  private:
    ByteSource *source_;  // never null
    RenderingSink *sink_; // never null
};

// Returns a refusal of the transcript at a line, with an excerpt.
Failure refusal(std::uint64_t line, RefusalKind kind, std::string_view excerpt) {
    return Refusal{.line = line, .kind = kind, .excerpt = std::string{excerpt}};
}

// Returns a failure of assembly as one of transcription, refusing at a line with its excerpt.
Failure transcription_failure(const AssemblyFailure &failure, std::uint64_t line,
                              std::string_view line_excerpt) {
    if (const auto *kind = std::get_if<LineRefusalKind>(&failure)) {
        return refusal(line, *kind, line_excerpt);
    }
    if (const auto *term_refusal = std::get_if<TermRefusal>(&failure)) {
        return refusal(line, ShownTermAsFact{}, excerpt_of(term_refusal->term));
    }
    return std::get<IoFailure>(failure);
}

// Classifies a line with the transcript's classifier, which the first non-blank line picks, and
// has the assembler consume its event; a blank line before the first non-blank line is skipped.
std::expected<void, AssemblyFailure> transcribe_line(std::string_view line,
                                                     std::optional<Classifier> &classifier,
                                                     std::optional<Solver> named,
                                                     Assembler &assembler) {
    if (!classifier && line.empty()) {
        return {};
    }
    if (!classifier) {
        const std::expected<Solver, LineRefusalKind> solver = solver_for(line, named);
        if (!solver) {
            return std::unexpected(AssemblyFailure{solver.error()});
        }
        classifier.emplace(*solver);
    }
    return classifier->classify(line)
        .transform_error([](LineRefusalKind kind) { return AssemblyFailure{kind}; })
        .and_then([&assembler](const Event &event) { return assembler.consume(event); });
}

// Ends the transcript: has the assembler consume the event that its classifier gives at the end,
// if any, then finish; a transcript that no classifier read has no input.
std::expected<Outcome, AssemblyFailure> end_transcript(const std::optional<Classifier> &classifier,
                                                       Assembler &assembler) {
    if (!classifier) {
        return Outcome{.status = Status::no_input, .emitted = 0};
    }
    const std::optional<Event> last_event = classifier->finish();
    const std::expected<void, AssemblyFailure> consumed =
        last_event ? assembler.consume(*last_event) : std::expected<void, AssemblyFailure>{};
    return consumed.and_then([&assembler] { return assembler.finish(); });
}

// Transcribes the transcript that input gives into an assembler, as the named solver's if one is
// named; returns the run's outcome, or the failure that stopped it at the last line read.
std::expected<Outcome, Failure> transcribe_into(ByteSource &input, Assembler &assembler,
                                                std::optional<Solver> named) {
    LineReader reader{input};
    std::string excerpt; // of the last line read
    excerpt.reserve(excerpt_bytes);
    const auto at_last_line = [&reader, &excerpt](const AssemblyFailure &failure) {
        return transcription_failure(failure, reader.line_number(), excerpt);
    };
    std::optional<Classifier> classifier;
    for (;;) {
        const std::expected<std::optional<std::string_view>, IoFailure> line = reader.next();
        if (!line) {
            return std::unexpected(Failure{line.error()});
        }
        if (!line->has_value()) {
            return end_transcript(classifier, assembler).transform_error(at_last_line);
        }
        excerpt.assign(excerpt_of(**line));
        if (const std::expected<void, AssemblyFailure> transcribed =
                transcribe_line(**line, classifier, named, assembler);
            !transcribed) {
            return std::unexpected(at_last_line(transcribed.error()));
        }
    }
}

} // namespace

std::expected<Outcome, Failure> transcribe(ByteSource &input, ByteSink &output,
                                           const Options &options) {
    RenderingSink sink{output, options.view};
    FlushingSource flushing_input{input, sink};
    Assembler assembler{options.selection, sink};
    std::expected<Outcome, Failure> outcome =
        transcribe_into(flushing_input, assembler, options.solver)
            .transform([&sink](const Outcome &done) {
                if (calls_for_no_models(done)) {
                    sink.render_no_models();
                }
                return done;
            });
    const std::expected<void, IoFailure> flushed = sink.flush();
    if (outcome && !flushed) {
        outcome = std::unexpected(Failure{flushed.error()});
    }
    return outcome;
}

} // namespace mkatoms
