#include "classify/clingo_lines.hpp"
#include "mkatoms/answer_set.hpp"
#include "mkatoms/entry.hpp"
#include "mkatoms/io.hpp"
#include "mkatoms/transcribe.hpp"
#include "mkatoms/view.hpp"
#include "streaming.hpp"
#include "transcript_shapes.hpp"

#include <benchmark/benchmark.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <ostream>
#include <ranges>
#include <regex>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

using mkatoms::Form;
using mkatoms::Separator;

// The number of atoms in the entry lines that the stages split and render.
constexpr std::size_t atoms_per_entry_line = 1'000;

// The number of answer sets in the transcript whose lines are classified.
constexpr std::size_t classified_answer_sets = 10'000;

// A benchmark of transcribe in memory: its name, and the shape and count of its transcript.
struct TranscribeBenchmark {
    std::string_view name;
    TranscriptShape shape;
    std::size_t count;
};

// The benchmarks of transcribe in memory, one of each transcript shape.
constexpr std::array transcribe_benchmarks{
    TranscribeBenchmark{
        .name = "transcribe/many-small", .shape = TranscriptShape::many_small, .count = 100'000},
    TranscribeBenchmark{
        .name = "transcribe/one-huge", .shape = TranscriptShape::one_huge, .count = 100'000},
    TranscribeBenchmark{
        .name = "transcribe/strings", .shape = TranscriptShape::strings, .count = 10'000},
    TranscribeBenchmark{
        .name = "transcribe/optimisation", .shape = TranscriptShape::optimisation, .count = 10'000},
};

// Returns the lines of a text, without their newlines.
std::vector<std::string_view> lines_of(std::string_view text) {
    return text | std::views::split('\n') |
           std::views::transform([](const auto &line) { return std::string_view{line}; }) |
           std::ranges::to<std::vector>();
}

// Returns an entry line of atoms_per_entry_line atoms, from p(1), with a separator.
std::string entry_line(Separator separator) {
    if (separator == Separator::space) {
        return generated_entry_line(atoms_per_entry_line);
    }
    return generated_entry_line(atoms_per_entry_line) | std::views::split(' ') |
           std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>();
}

// Returns a count of bytes as Google Benchmark counts them.
std::int64_t counted_bytes(std::size_t bytes) { return static_cast<std::int64_t>(bytes); }

// Measures split_entries on an entry line with a separator.
void split_entries_stage(benchmark::State &state, Separator separator) {
    const std::string line = entry_line(separator);
    std::vector<mkatoms::Entry> entries;
    for ([[maybe_unused]] const auto iteration : state) {
        benchmark::DoNotOptimize(mkatoms::split_entries(line, separator, entries));
    }
    state.SetBytesProcessed(state.iterations() * counted_bytes(line.size()));
}

// Measures ClingoLines::classify on the lines of a transcript of many small answer sets.
void classify_stage(benchmark::State &state) {
    const std::string transcript =
        generated_transcript(TranscriptShape::many_small, classified_answer_sets);
    const std::vector<std::string_view> lines = lines_of(transcript);
    for ([[maybe_unused]] const auto iteration : state) {
        mkatoms::ClingoLines classifier;
        std::ranges::for_each(lines, [&classifier](std::string_view line) {
            benchmark::DoNotOptimize(classifier.classify(line));
        });
    }
    state.SetBytesProcessed(state.iterations() * counted_bytes(transcript.size()));
}

// Measures render on an answer set of a thousand atoms, in a form.
void render_stage(benchmark::State &state, Form form) {
    mkatoms::AnswerSet answer_set;
    if (!answer_set.assign_entries(entry_line(Separator::space), Separator::space)) {
        state.SkipWithError("the entry line is malformed");
        return;
    }
    const mkatoms::ViewOptions view{.form = form};
    std::string rendered;
    for ([[maybe_unused]] const auto iteration : state) {
        rendered.clear();
        benchmark::DoNotOptimize(mkatoms::render(answer_set, 1, view, rendered));
    }
    state.SetBytesProcessed(state.iterations() * counted_bytes(rendered.size()));
}

// Measures transcribe on a transcript of a shape, from memory to a sink that discards it.
void transcribe_stage(benchmark::State &state, TranscriptShape shape, std::size_t count) {
    const std::string transcript = generated_transcript(shape, count);
    for ([[maybe_unused]] const auto iteration : state) {
        state.PauseTiming();
        ChunkedSource input{transcript, mkatoms::io_chunk_bytes};
        DiscardingSink output;
        state.ResumeTiming();
        benchmark::DoNotOptimize(mkatoms::transcribe(input, output, {}));
    }
    state.SetBytesProcessed(state.iterations() * counted_bytes(transcript.size()));
}

// The heading of the CPU caches in Google Benchmark's console context.
constexpr std::string_view caches_heading = "CPU Caches:";

// The indent of each line that lists a cache under the heading.
constexpr std::string_view cache_line_indent = "  ";

// Returns a line of Google Benchmark's console context without the CPU frequency figure that
// follows the number of CPUs, as in "Run on (14 X 24 MHz CPU s)".
std::string without_frequency(std::string_view line) {
    return std::regex_replace(std::string{line}, std::regex{R"(^(Run on \(\d+) X [0-9.]+ MHz)"},
                              "$1");
}

// Returns Google Benchmark's console context without its CPU frequency figure and its CPU caches.
std::string corrected_console_context(std::string_view context) {
    return context | std::views::split('\n') |
           std::views::transform([](const auto &line) { return std::string_view{line}; }) |
           std::views::chunk_by([](std::string_view /*line*/, std::string_view next) {
               return next.starts_with(cache_line_indent);
           }) |
           std::views::filter([](const auto &lines) { return lines.front() != caches_heading; }) |
           std::views::join | std::views::transform(without_frequency) |
           std::views::join_with('\n') | std::ranges::to<std::string>();
}

// Reports as Google Benchmark's default display reporter does, but writes the context of its
// console format without the CPU frequency figure and the CPU caches; other formats pass unchanged.
class ConsoleContextCorrectingReporter final : public benchmark::BenchmarkReporter {
  public:
    ConsoleContextCorrectingReporter() : reporter_{benchmark::CreateDefaultDisplayReporter()} {}

    bool ReportContext(const Context &context) override {
        if (dynamic_cast<benchmark::ConsoleReporter *>(reporter_.get()) == nullptr) {
            return reporter_->ReportContext(context);
        }
        std::ostream &errors = reporter_->GetErrorStream();
        std::ostringstream written;
        reporter_->SetErrorStream(&written);
        const bool reported = reporter_->ReportContext(context);
        reporter_->SetErrorStream(&errors);
        errors << corrected_console_context(written.str());
        return reported;
    }

    void ReportRunsConfig(double min_time, bool has_explicit_iters,
                          benchmark::IterationCount iters) override {
        reporter_->ReportRunsConfig(min_time, has_explicit_iters, iters);
    }

    void ReportRuns(const std::vector<Run> &report) override { reporter_->ReportRuns(report); }

    void Finalize() override { reporter_->Finalize(); }

    void List(const std::vector<benchmark::internal::BenchmarkInstance> &benchmarks) override {
        reporter_->List(benchmarks);
    }

  private:
    std::unique_ptr<benchmark::BenchmarkReporter> reporter_;
};

} // namespace

// Measures each stage of transcription, and transcription itself on each transcript shape.
// NOLINTNEXTLINE(bugprone-exception-escape): std::terminate names what ends the benchmarks
int main(int argc, char **argv) {
    benchmark::Initialize(&argc, argv);
    if (benchmark::ReportUnrecognizedArguments(argc, argv)) {
        return EXIT_FAILURE;
    }
    benchmark::RegisterBenchmark("split_entries/space", split_entries_stage, Separator::space);
    benchmark::RegisterBenchmark("split_entries/comma_space", split_entries_stage,
                                 Separator::comma_space);
    benchmark::RegisterBenchmark("ClingoLines::classify", classify_stage);
    benchmark::RegisterBenchmark("render/plain", render_stage, Form::plain);
    benchmark::RegisterBenchmark("render/facts", render_stage, Form::facts);
    std::ranges::for_each(transcribe_benchmarks, [](const TranscribeBenchmark &measured) {
        benchmark::RegisterBenchmark(std::string{measured.name}, transcribe_stage, measured.shape,
                                     measured.count);
    });
    ConsoleContextCorrectingReporter reporter;
    benchmark::RunSpecifiedBenchmarks(&reporter);
    benchmark::Shutdown();
}
