#include "transcribe.hpp"

#include "assembler.hpp"
#include "classify/solvers.hpp"
#include "io.hpp"
#include "printing.hpp" // IWYU pragma: keep
#include "refusal.hpp"
#include "streaming.hpp"
#include "transcribing.hpp"
#include "view.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using mkatoms::Failure;
using mkatoms::io_chunk_bytes;
using mkatoms::IoFailure;
using mkatoms::LineRefusalKind;
using mkatoms::Outcome;
using mkatoms::Refusal;
using mkatoms::RefusalKind;
using mkatoms::ShownTermAsFact;
using mkatoms::Solver;
using mkatoms::Status;

// The preamble of a clingo transcript.
constexpr std::string_view clingo_preamble = "clingo version 5.8.2\n"
                                             "Reading from program.lp\n"
                                             "Solving...\n";

// A clingo transcript of the answer sets {a} and {b}.
constexpr std::string_view two_answer_sets = "clingo version 5.8.2\n"
                                             "Reading from program.lp\n"
                                             "Solving...\n"
                                             "Answer: 1 (Time: 0.000s)\n"
                                             "a\n"
                                             "Answer: 2 (Time: 0.000s)\n"
                                             "b\n"
                                             "SATISFIABLE\n";

// A DLV 2 transcript whose last answer set completes at the end of the input, with a cost worse
// than the pending candidate's.
constexpr std::string_view worse_cost_at_end = "DLV 2.1.2\n"
                                               "\n"
                                               "{a}\n"
                                               "COST 1@1\n"
                                               "{b}\n"
                                               "COST 2@1\n";

// A clingo transcript whose last line, line 8, is refused after the answer set {a} is emitted.
constexpr std::string_view refused_after_output = "clingo version 5.8.2\n"
                                                  "Reading from program.lp\n"
                                                  "Solving...\n"
                                                  "Answer: 1 (Time: 0.000s)\n"
                                                  "a\n"
                                                  "Answer: 2 (Time: 0.000s)\n"
                                                  "b\n"
                                                  "not a line of clingo's\n";

// The two bytes of é in UTF-8.
constexpr std::string_view e_acute = "\xC3\xA9";

// A failure to write the output to a full disk.
constexpr IoFailure disk_full{.act = IoFailure::Act::write_output, .error_number = ENOSPC};

// A failure to read the input from a pipe whose writer has gone.
constexpr IoFailure broken_pipe{.act = IoFailure::Act::read_input, .error_number = EPIPE};

// What the plain view writes for an answer set of the atom a.
constexpr std::string_view rendered_answer_set = "a\n::endmodel\n";

// Returns the failure that refuses a transcript at a line, with the line's excerpt.
std::unexpected<Failure> refused(std::uint64_t line, RefusalKind kind, std::string excerpt) {
    return std::unexpected(
        Failure{Refusal{.line = line, .kind = kind, .excerpt = std::move(excerpt)}});
}

// Returns a failure to read or write as one of transcription.
std::unexpected<Failure> failed(IoFailure failure) { return std::unexpected(Failure{failure}); }

// Returns a text with each newline preceded by a carriage return.
std::string with_crlf(std::string_view text) {
    return text | std::views::split('\n') | std::views::join_with(std::string_view{"\r\n"}) |
           std::ranges::to<std::string>();
}

// The preamble of a DLV 2 transcript.
constexpr std::string_view dlv_preamble = "DLV 2.1.2\n\n";

// A DLV 2 answer set of the atom a, which the plain view writes in more bytes than it reads.
constexpr std::string_view brace_answer_set = "{a}\n";

// Returns a DLV 2 transcript of as many copies of a printed answer set as one read holds.
std::string one_read_of_brace_answer_sets(std::string_view answer_set) {
    const std::size_t count = (io_chunk_bytes - dlv_preamble.size()) / answer_set.size();
    return std::string{dlv_preamble} + (std::views::repeat(answer_set, count) | std::views::join |
                                        std::ranges::to<std::string>());
}

// Returns a DLV 2 transcript of one answer set of more atoms a than a chunk of output holds.
std::string one_answer_set_beyond_a_chunk() {
    constexpr std::string_view atom_line = "a\n";
    const std::size_t atoms = (io_chunk_bytes / atom_line.size()) + 1;
    return std::string{dlv_preamble} + "{" +
           (std::views::repeat(std::string_view{"a"}, atoms) |
            std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>()) +
           "}\n";
}

// Returns a clingo transcript of answer sets of the atom a, enough for the plain view to write more
// than a number of chunks.
std::string answer_sets_filling(std::size_t chunks) {
    const std::size_t count = (chunks * io_chunk_bytes / rendered_answer_set.size()) + 1;
    return std::string{clingo_preamble} +
           (std::views::iota(std::size_t{1}, count + 1) |
            std::views::transform([](std::size_t number) {
                return "Answer: " + std::to_string(number) + " (Time: 0.000s)\na\n";
            }) |
            std::views::join | std::ranges::to<std::string>()) +
           "SATISFIABLE\n";
}

} // namespace

TEST_CASE("empty input's status is no input") {
    const Transcribed empty = transcribed("");
    CHECK(empty.result == Outcome{Status::no_input, 0});
    CHECK(empty.output.empty());
}

TEST_CASE("text that is not solver output is refused at its first non-blank line") {
    const auto [text, line] = GENERATE(table<std::string_view, std::uint64_t>({
        {"a :- not b.\nb :- not a.\n", 1},
        {"\n\na :- not b.\nb :- not a.\n", 3},
    }));
    CAPTURE(text);
    CHECK(transcribed(std::string{text}).result ==
          refused(line, LineRefusalKind::unrecognised_input, "a :- not b."));
}

TEST_CASE("the excerpt of a refused line cuts a character at its 80th byte") {
    const std::string before(mkatoms::excerpt_bytes - 1, 'x');
    CHECK(transcribed(before + std::string{e_acute} + "\n").result ==
          refused(1, LineRefusalKind::unrecognised_input,
                  before + std::string{e_acute.substr(0, 1)}));
}

TEST_CASE("a second transcript after the first is refused") {
    CHECK(transcribed(std::string{two_answer_sets} + std::string{two_answer_sets}).result ==
          refused(9, LineRefusalKind::unrecognised_line, "clingo version 5.8.2"));
}

TEST_CASE("crlf and lf transcripts give the same bytes") {
    const Transcribed lf = transcribed(std::string{two_answer_sets});
    REQUIRE(lf.result == Outcome{Status::conclusive, 2});
    const Transcribed crlf = transcribed(with_crlf(two_answer_sets));
    CHECK(crlf.output == lf.output);
    CHECK(crlf.result == lf.result);
}

TEST_CASE("output before a refusal is written") {
    const Transcribed refusal =
        transcribed(std::string{refused_after_output} + "Answer: 3 (Time: 0.000s)\n"
                                                        "c\n"
                                                        "SATISFIABLE\n");
    REQUIRE(refusal.result ==
            refused(8, LineRefusalKind::unrecognised_line, "not a line of clingo's"));
    CHECK(refusal.output == "a\n::endmodel\n");
}

TEST_CASE("a refusal at the end of input is reported at its last line") {
    const auto [transcript, view, failure] =
        GENERATE(table<std::string_view, mkatoms::ViewOptions, std::unexpected<Failure>>({
            {worse_cost_at_end, {}, refused(6, LineRefusalKind::cost_worsened, "COST 2@1")},
            {"clingo version 5.8.2\nReading from program.lp\nSolving...\n"
             "Answer: 1 (Time: 0.000s)\na\nOptimization: 1\n"
             "Answer: 2 (Time: 0.000s)\nb\nOptimization: 2\n",
             {},
             refused(9, LineRefusalKind::cost_worsened, "Optimization: 2")},
            {"clingo version 5.8.2\nReading from program.lp\nSolving...\n"
             "Answer: 1 (Time: 0.000s)\n3\nOptimization: 1\n",
             {.form = mkatoms::Form::facts},
             refused(6, ShownTermAsFact{}, "3")},
        }));
    CAPTURE(transcript);
    CHECK(transcribed(std::string{transcript}, {.view = view}).result == failure);
}

TEST_CASE("a refusal leaves the pending candidate unwritten") {
    const Transcribed refusal = transcribed(std::string{worse_cost_at_end});
    REQUIRE_FALSE(refusal.result.has_value());
    CHECK(refusal.output.empty());
}

TEST_CASE("a cost after a bound line is the cost of the answer set before it") {
    const Transcribed transcription = transcribed("WASP 2.0\n"
                                                  "\n"
                                                  "{a}\n"
                                                  "COST UB: 2\n"
                                                  "COST 2@1\n"
                                                  "{b}\n"
                                                  "COST UB: 1\n"
                                                  "COST 1@1\n"
                                                  "OPTIMUM\n");
    CHECK(transcription.result == Outcome{Status::conclusive, 1});
    CHECK(transcription.output == "b\n::endmodel\n");
}

TEST_CASE("a progression line leaves the answer set before it open") {
    CHECK(transcribed(std::string{clingo_preamble} + "Answer: 1 (Time: 0.000s)\n"
                                                     "a\n"
                                                     "Optimization: 1\n"
                                                     "Answer: 2 (Time: 0.000s)\n"
                                                     "b\n"
                                                     "Optimization: 2\n"
                                                     "Progression : [1;2] (Error: 1 Time: 0.000s)\n"
                                                     "OPTIMUM FOUND\n")
              .result == refused(11, LineRefusalKind::cost_worsened, "OPTIMUM FOUND"));
}

TEST_CASE("a named solver that another solver's banner contradicts is refused") {
    CHECK(transcribed(recorded_file("clingo/opt", "output.txt"), {.solver = Solver::wasp}).result ==
          refused(1, LineRefusalKind::contradicting_banner, "clingo version 5.8.2"));
}

TEST_CASE("a named solver is not contradicted by a first non-blank line that is not a banner") {
    const auto [solver, transcript] = GENERATE(table<Solver, std::string_view>({
        {Solver::clingo, "Answer: 1 (Time: 0.000s)\na\nSATISFIABLE\n"},
        {Solver::dlv, "{a}\n"},
        {Solver::wasp, "{a}\n"},
    }));
    CAPTURE(solver);
    CHECK(transcribed(std::string{transcript}, {.solver = solver}).result ==
          Outcome{Status::conclusive, 1});
}

TEST_CASE("the first non-blank line picks the classifier") {
    CHECK(transcribed("\n\nWASP 2.0\n\n{a}\n").result == Outcome{Status::conclusive, 1});
}

TEST_CASE("a shown term written as a fact is refused at the line that emits it") {
    CHECK(transcribed(std::string{clingo_preamble} + "Answer: 1 (Time: 0.000s)\n3\nSATISFIABLE\n",
                      {.view = {.form = mkatoms::Form::facts}})
              .result == refused(6, ShownTermAsFact{}, "3"));
}

TEST_CASE("the excerpt of a shown term refused as a fact is the term's first 80 bytes") {
    const std::string term = "\"" + std::string(mkatoms::excerpt_bytes, 'x') + "\"";
    CHECK(transcribed(std::string{clingo_preamble} + "Answer: 1 (Time: 0.000s)\na " + term +
                          "\nSATISFIABLE\n",
                      {.view = {.form = mkatoms::Form::facts}})
              .result == refused(6, ShownTermAsFact{}, term.substr(0, mkatoms::excerpt_bytes)));
}

TEST_CASE("an answer set never emitted is never refused for its shown term") {
    CHECK(transcribed(std::string{clingo_preamble} + "Answer: 1 (Time: 0.000s)\n"
                                                     "3\n"
                                                     "Optimization: 2\n"
                                                     "Answer: 2 (Time: 0.000s)\n"
                                                     "a\n"
                                                     "Optimization: 1\n"
                                                     "OPTIMUM FOUND\n",
                      {.view = {.form = mkatoms::Form::facts}})
              .output == "a.\n%%endmodel\n");
}

TEST_CASE("emitted answer sets are numbered from 1") {
    CHECK(transcribed(std::string{two_answer_sets},
                      {.view = {.wrapping = mkatoms::Wrapping::meta_model}})
              .output == "holds_in(a,1)\nholds_in(b,2)\n");
}

TEST_CASE("the no-models line is written in the form of the view") {
    CHECK(transcribed(std::string{clingo_preamble} + "UNSATISFIABLE\n",
                      {.view = {.form = mkatoms::Form::facts}})
              .output == "%*** no models found.\n");
}

TEST_CASE("gathered output is written at the answer set that fills a chunk") {
    const auto [answer_set, rendering] = GENERATE(table<std::string_view, std::string_view>({
        {brace_answer_set, rendered_answer_set}, // 13 bytes, which pass a chunk's end
        {"{abcd}\n", "abcd\n::endmodel\n"},      // 16 bytes, which fill a chunk exactly
    }));
    CAPTURE(answer_set);
    ChunkedSource input{one_read_of_brace_answer_sets(answer_set), io_chunk_bytes};
    CollectingSink output;
    REQUIRE(mkatoms::transcribe(input, output, {}).has_value());
    const std::vector<std::string> &writes = output.writes();
    REQUIRE(std::ranges::any_of(
        writes, [](const std::string &write) { return write.size() >= io_chunk_bytes; }));
    CHECK(std::ranges::all_of(writes, [rendering](const std::string &write) {
        return write.size() < io_chunk_bytes + rendering.size();
    }));
}

TEST_CASE("output that gathers slower than its input is written at most once a read") {
    ChunkedSource input{answer_sets_filling(3), io_chunk_bytes};
    CollectingSink output;
    REQUIRE(mkatoms::transcribe(input, output, {}).has_value());
    CHECK(output.writes().size() <= input.reads_served());
}

TEST_CASE("an emitted answer set is written before the next read") {
    CollectingSink output;
    WatchingSource input{std::string{two_answer_sets}, output};
    REQUIRE(mkatoms::transcribe(input, output, {}).has_value());
    CHECK(input.output_before("b") == "a\n::endmodel\n");
}

TEST_CASE("a failure to write the output is an I/O failure") {
    ChunkedSource input{std::string{two_answer_sets}, io_chunk_bytes};
    FailingSink output{disk_full};
    CHECK(mkatoms::transcribe(input, output, {}) == failed(disk_full));
}

TEST_CASE("a failure to write a full chunk is an I/O failure") {
    ChunkedSource input{one_read_of_brace_answer_sets(brace_answer_set), io_chunk_bytes};
    FailingSink output{disk_full};
    CHECK(mkatoms::transcribe(input, output, {}) == failed(disk_full));
}

TEST_CASE("a failure to write an answer set emitted at the end is an I/O failure") {
    ChunkedSource input{one_answer_set_beyond_a_chunk(), io_chunk_bytes};
    FailingSink output{disk_full};
    CHECK(mkatoms::transcribe(input, output, {}) == failed(disk_full));
}

TEST_CASE("a failure to write the output still gathered at the end is an I/O failure") {
    ChunkedSource input{std::string{dlv_preamble} + std::string{brace_answer_set}, io_chunk_bytes};
    FailingSink output{disk_full};
    CHECK(mkatoms::transcribe(input, output, {}) == failed(disk_full));
}

TEST_CASE("a refusal is reported rather than a later failure to write") {
    ChunkedSource input{std::string{refused_after_output}, io_chunk_bytes};
    FailingSink output{disk_full};
    CHECK(mkatoms::transcribe(input, output, {}) ==
          refused(8, LineRefusalKind::unrecognised_line, "not a line of clingo's"));
}

TEST_CASE("a failure to read the input is an I/O failure") {
    FailingSource input{std::string{two_answer_sets}, broken_pipe};
    CollectingSink output;
    CHECK(mkatoms::transcribe(input, output, {}) == failed(broken_pipe));
}

TEST_CASE("output before a read failure is written") {
    FailingSource input{std::string{clingo_preamble} + "Answer: 1 (Time: 0.000s)\na\n"
                                                       "Answer: 2 (Time: 0.000s)\nb\n",
                        broken_pipe};
    CollectingSink output;
    REQUIRE_FALSE(mkatoms::transcribe(input, output, {}).has_value());
    CHECK(output.bytes() == "a\n::endmodel\n");
}
