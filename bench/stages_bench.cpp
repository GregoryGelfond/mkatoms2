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
#include <cstddef>
#include <cstdint>
#include <ranges>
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

// Returns the lines of a text, without their newlines.
std::vector<std::string_view> lines_of(std::string_view text) {
    return text | std::views::split('\n') |
           std::views::transform([](const auto &line) { return std::string_view{line}; }) |
           std::ranges::to<std::vector>();
}

// The line of a generated one-huge transcript that holds its entries: the one after the preamble's
// three lines and the answer header, counting from 0.
constexpr std::size_t one_huge_entry_line_index = 4;

// Returns an entry line of atoms_per_entry_line atoms, from p(1), with a separator.
std::string entry_line(Separator separator) {
    const std::string transcript =
        generated_transcript(TranscriptShape::one_huge, atoms_per_entry_line);
    const std::string_view spaced = lines_of(transcript).at(one_huge_entry_line_index);
    if (separator == Separator::space) {
        return std::string{spaced};
    }
    return spaced | std::views::split(' ') | std::views::join_with(std::string_view{", "}) |
           std::ranges::to<std::string>();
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

} // namespace

// Measures each stage of transcription, and transcription itself on each transcript shape.
int main(int argc, char **argv) {
    benchmark::Initialize(&argc, argv);
    benchmark::RegisterBenchmark("split_entries/space", split_entries_stage, Separator::space);
    benchmark::RegisterBenchmark("split_entries/comma_space", split_entries_stage,
                                 Separator::comma_space);
    benchmark::RegisterBenchmark("ClingoLines::classify", classify_stage);
    benchmark::RegisterBenchmark("render/plain", render_stage, Form::plain);
    benchmark::RegisterBenchmark("render/facts", render_stage, Form::facts);
    benchmark::RegisterBenchmark("transcribe/many-small", transcribe_stage,
                                 TranscriptShape::many_small, 100'000);
    benchmark::RegisterBenchmark("transcribe/one-huge", transcribe_stage, TranscriptShape::one_huge,
                                 100'000);
    benchmark::RegisterBenchmark("transcribe/strings", transcribe_stage, TranscriptShape::strings,
                                 10'000);
    benchmark::RegisterBenchmark("transcribe/optimisation", transcribe_stage,
                                 TranscriptShape::optimisation, 10'000);
    benchmark::RunSpecifiedBenchmarks();
    benchmark::Shutdown();
}
