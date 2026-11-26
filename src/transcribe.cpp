#include "mkatoms/transcribe.hpp"

#include "classify/classifier.hpp"
#include "mkatoms/answer_set.hpp"
#include "mkatoms/assembler.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/io.hpp"
#include "mkatoms/lifetime.hpp"
#include "mkatoms/refusal.hpp"
#include "mkatoms/solver.hpp"
#include "mkatoms/view.hpp"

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

// Transcribes a transcript into an assembler, with the classifier its first non-blank line picks.
class Transcription {
  public:
    // Transcribes the transcript that input gives into assembler, as the named solver's if any.
    Transcription(ByteSource &input MKATOMS_LIFETIME_BOUND,
                  Assembler &assembler MKATOMS_LIFETIME_BOUND, std::optional<Solver> named)
        : reader_{input}, assembler_{&assembler}, named_{named} {
        excerpt_.reserve(excerpt_bytes);
    }

    // Reads the transcript to its end, returning the run's report or the failure that stopped it.
    std::expected<Report, Failure> run() {
        return first_non_blank_line().and_then([this](std::optional<std::string_view> line) {
            return line ? transcribe_from(*line) : end(std::nullopt, std::nullopt);
        });
    }

  private:
    // Returns the next line, keeping its excerpt, or none at the end of the input.
    std::expected<std::optional<std::string_view>, Failure> next_line() {
        return reader_.next()
            .transform([this](std::optional<std::string_view> line) {
                if (line) {
                    excerpt_.assign(excerpt_of(*line));
                }
                return line;
            })
            .transform_error([](const IoFailure &failure) { return Failure{failure}; });
    }

    // Returns the first non-blank line, past the blank lines before it, or none if there is none.
    std::expected<std::optional<std::string_view>, Failure> first_non_blank_line() {
        const std::optional<std::string_view> blank_line = std::string_view{};
        for (;;) {
            std::expected<std::optional<std::string_view>, Failure> line = next_line();
            if (line != blank_line) {
                return line;
            }
        }
    }

    // Picks the classifier at the first non-blank line, or refuses that line, then transcribes it
    // and every line after it.
    std::expected<Report, Failure> transcribe_from(std::string_view first_line) {
        return solver_for(first_line, named_)
            .transform_error(
                [this](LineRefusalKind kind) { return refusal(refusal_kind(kind), excerpt_); })
            .and_then([this, first_line](Solver solver) {
                Classifier classifier{solver};
                return transcribe_line(classifier, first_line).and_then([this, &classifier] {
                    return transcribe_rest(classifier);
                });
            });
    }

    // Transcribes every line after the first non-blank line with a classifier, then ends the
    // transcript.
    std::expected<Report, Failure> transcribe_rest(Classifier &classifier) {
        for (;;) {
            const std::expected<std::optional<std::string_view>, Failure> line = next_line();
            if (!line) {
                return std::unexpected(line.error());
            }
            if (!line->has_value()) {
                return end(classifier.finish(), classifier.solver());
            }
            if (const std::expected<void, Failure> transcribed =
                    transcribe_line(classifier, **line);
                !transcribed) {
                return std::unexpected(transcribed.error());
            }
        }
    }

    // Classifies a line with a classifier and has the assembler consume its event.
    std::expected<void, Failure> transcribe_line(Classifier &classifier, std::string_view line) {
        return classifier.classify(line)
            .transform_error([](LineRefusalKind kind) { return AssemblyFailure{kind}; })
            .and_then([this](const Event &event) { return assembler_->consume(event); })
            .transform_error(
                [this](const AssemblyFailure &failure) { return at_last_line(failure); });
    }

    // Ends the transcript: has the assembler consume the event its end gives, if any, then finish,
    // reporting the solver whose classifier read the transcript, if one did.
    std::expected<Report, Failure> end(std::optional<Event> last_event,
                                       std::optional<Solver> solver) {
        const std::expected<void, AssemblyFailure> consumed =
            last_event ? assembler_->consume(*last_event) : std::expected<void, AssemblyFailure>{};
        return consumed.and_then([this] { return assembler_->finish(); })
            .transform([solver](const Outcome &outcome) {
                return Report{.outcome = outcome, .solver = solver};
            })
            .transform_error(
                [this](const AssemblyFailure &failure) { return at_last_line(failure); });
    }

    // Returns a failure of assembly as one of transcription, refusing at the last line read.
    [[nodiscard]] Failure at_last_line(const AssemblyFailure &failure) const {
        if (const auto *kind = std::get_if<LineRefusalKind>(&failure)) {
            return refusal(refusal_kind(*kind), excerpt_);
        }
        if (const auto *term_refusal = std::get_if<TermRefusal>(&failure)) {
            return refusal(RefusalKind::shown_term_as_fact, excerpt_of(term_refusal->term));
        }
        return std::get<IoFailure>(failure);
    }

    // Returns a refusal of the transcript at the last line read, with an excerpt.
    [[nodiscard]] Failure refusal(RefusalKind kind, std::string_view excerpt) const {
        return Refusal{
            .line = reader_.line_number(), .kind = kind, .excerpt = std::string{excerpt}};
    }

    LineReader reader_;
    Assembler *assembler_; // never null
    std::optional<Solver> named_;
    std::string excerpt_; // of the last line read
};

} // namespace

std::expected<Report, Failure> transcribe(ByteSource &input, ByteSink &output,
                                          const Options &options) {
    RenderingSink sink{output, options.view};
    FlushingSource flushing_input{input, sink};
    Assembler assembler{options.selection, sink};
    std::expected<Report, Failure> report =
        Transcription{flushing_input, assembler, options.solver}.run().transform(
            [&sink](const Report &done) {
                if (calls_for_no_models(done.outcome)) {
                    sink.render_no_models();
                }
                return done;
            });
    const std::expected<void, IoFailure> flushed = sink.flush();
    if (report && !flushed) {
        report = std::unexpected(Failure{flushed.error()});
    }
    return report;
}

} // namespace mkatoms
