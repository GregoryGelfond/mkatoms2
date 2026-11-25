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

// Returns the solver whose classifier reads a transcript that a first non-blank line begins: the
// named solver, or else the solver recognised; refuses a line that no solver is recognised from,
// and a banner of another solver than the one named.
std::expected<Solver, RefusalKind> solver_for(std::string_view first_line,
                                              std::optional<Solver> named) {
    if (!named) {
        const std::optional<Solver> recognised = recognise(first_line);
        if (!recognised) {
            return std::unexpected(RefusalKind::unrecognised_input);
        }
        return *recognised;
    }
    const std::optional<Solver> banner = solver_of_banner(first_line);
    if (banner && *banner != *named) {
        return std::unexpected(RefusalKind::contradicting_banner);
    }
    return *named;
}

// Whether an outcome calls for the no-models line: a conclusive run that emitted no answer set.
bool calls_for_no_models(const Outcome &outcome) noexcept {
    return outcome.status == Status::conclusive && outcome.emitted == 0;
}

// Renders each answer set an assembler emits, numbering them from 1, and writes the rendered
// bytes once a chunk of them has gathered.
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

    // Writes the gathered bytes, if there are any, and drops them whether or not the write
    // succeeds.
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

// Reads a transcript's lines, classifies each with the classifier its first non-blank line picks,
// and has an assembler consume each event.
class Transcription {
  public:
    // Reads the transcript that input gives into assembler, with the classifier of the named
    // solver, if there is one.
    Transcription(ByteSource &input MKATOMS_LIFETIME_BOUND,
                  Assembler &assembler MKATOMS_LIFETIME_BOUND, std::optional<Solver> named)
        : reader_{input}, assembler_{&assembler}, named_{named} {
        excerpt_.reserve(excerpt_bytes);
    }

    // Reads the transcript to its end, returning the run's report or the failure that stopped it.
    std::expected<Report, Failure> run() {
        for (;;) {
            const std::expected<std::optional<std::string_view>, IoFailure> line = reader_.next();
            if (!line) {
                return std::unexpected(Failure{line.error()});
            }
            if (!line->has_value()) {
                return end();
            }
            if (const std::expected<void, Failure> taken = take(**line); !taken) {
                return std::unexpected(taken.error());
            }
        }
    }

  private:
    // Takes in a line: before the first non-blank line, a blank one is skipped; the first picks
    // the classifier; each from it on is classified and consumed.
    std::expected<void, Failure> take(std::string_view line) {
        excerpt_.assign(excerpt_of(line));
        if (classifier_) {
            return classify(line);
        }
        if (line.empty()) {
            return {};
        }
        return pick_classifier(line).and_then([this, line] { return classify(line); });
    }

    // Picks the classifier that the first non-blank line and the named solver give, or refuses
    // the line.
    std::expected<void, Failure> pick_classifier(std::string_view first_line) {
        return solver_for(first_line, named_)
            .transform([this](Solver solver) { classifier_.emplace(solver); })
            .transform_error([this](RefusalKind kind) { return refusal(kind, excerpt_); });
    }

    // Classifies a line and has the assembler consume its event.
    std::expected<void, Failure> classify(std::string_view line) {
        return classifier_->classify(line)
            .transform_error([](RefusalKind kind) { return AssemblyFailure{kind}; })
            .and_then([this](const Event &event) { return assembler_->consume(event); })
            .transform_error(
                [this](const AssemblyFailure &failure) { return at_last_line(failure); });
    }

    // Ends the transcript: has the assembler consume the event its end gives, if any, then finish.
    std::expected<Report, Failure> end() {
        const std::optional<Event> last_event =
            classifier_.and_then([](const Classifier &classifier) { return classifier.finish(); });
        const std::expected<void, AssemblyFailure> consumed =
            last_event ? assembler_->consume(*last_event) : std::expected<void, AssemblyFailure>{};
        return consumed.and_then([this] { return assembler_->finish(); })
            .transform([this](const Outcome &outcome) { return Report{outcome, solver()}; })
            .transform_error(
                [this](const AssemblyFailure &failure) { return at_last_line(failure); });
    }

    // Returns the solver whose classifier was picked, if one was.
    [[nodiscard]] std::optional<Solver> solver() const {
        return classifier_.transform(
            [](const Classifier &classifier) { return classifier.solver(); });
    }

    // Returns a failure of assembly as a failure of transcription: a refusal at the last line
    // read, quoting that line or the term refused, or the I/O failure.
    [[nodiscard]] Failure at_last_line(const AssemblyFailure &failure) const {
        if (const auto *kind = std::get_if<RefusalKind>(&failure)) {
            return refusal(*kind, excerpt_);
        }
        if (const auto *term_refusal = std::get_if<TermRefusal>(&failure)) {
            return refusal(RefusalKind::shown_term_as_fact, excerpt_of(term_refusal->term));
        }
        return std::get<IoFailure>(failure);
    }

    // Returns a refusal of the transcript at the last line read, with an excerpt.
    [[nodiscard]] Failure refusal(RefusalKind kind, std::string_view excerpt) const {
        return Refusal{reader_.line_number(), kind, std::string{excerpt}};
    }

    LineReader reader_;
    Assembler *assembler_; // never null
    std::optional<Solver> named_;
    std::optional<Classifier> classifier_; // picked at the first non-blank line
    std::string excerpt_;                  // of the last line read
};

} // namespace

std::expected<Report, Failure> transcribe(ByteSource &input, ByteSink &output,
                                          const Options &options) {
    RenderingSink sink{output, options.view};
    FlushingSource flushing_input{input, sink};
    Assembler assembler{options.selection, sink};
    std::expected<Report, Failure> report =
        Transcription{flushing_input, assembler, options.solver}.run();
    if (report && calls_for_no_models(report->outcome)) {
        sink.render_no_models();
    }
    const std::expected<void, IoFailure> flushed = sink.flush();
    if (report && !flushed) {
        report = std::unexpected(Failure{flushed.error()});
    }
    return report;
}

} // namespace mkatoms
