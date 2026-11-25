#include "transcript_shapes.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>

namespace {

// A transcript shape and the name that names it.
struct NamedShape {
    std::string_view name;
    TranscriptShape shape;
};

// Each transcript shape with its name.
constexpr std::array named_shapes{
    NamedShape{.name = "many-small", .shape = TranscriptShape::many_small},
    NamedShape{.name = "one-huge", .shape = TranscriptShape::one_huge},
    NamedShape{.name = "strings", .shape = TranscriptShape::strings},
    NamedShape{.name = "optimisation", .shape = TranscriptShape::optimisation},
};

// The lines of a transcript before its first answer set.
constexpr std::string_view preamble = "clingo version 5.8.2\n"
                                      "Reading from program.lp\n"
                                      "Solving...\n";

// The statistics after the conclusion, from the line after the model count.
constexpr std::string_view statistics_after_models =
    "Calls        : 1\n"
    "Time         : 0.001s (Solving: 0.00s 1st Model: 0.00s Unsat: 0.00s)\n"
    "CPU Time     : 0.001s\n";

// The number of atoms in each answer set of the many-small and optimisation shapes.
constexpr std::size_t small_answer_set_atoms = 5;

// The text that each string of the strings shape repeats: escaped quotes and backslashes, spaces
// and commas.
constexpr std::string_view escape_heavy_text = R"(a \"quoted\" word, a back\\slash, )";

// How many times each string of the strings shape repeats its text.
constexpr std::size_t escape_heavy_repeats = 8;

// The number of strings in each answer set of the strings shape.
constexpr std::size_t strings_per_answer_set = 2;

// Returns the numbers from 1 to last.
auto from_one_to(std::size_t last) { return std::views::iota(std::size_t{1}, last + 1); }

// Returns the entries that entry_of makes from the numbers from 1 to count, joined by spaces.
template <typename EntryOf> std::string entries_of(std::size_t count, EntryOf entry_of) {
    return from_one_to(count) | std::views::transform(entry_of) | std::views::join_with(' ') |
           std::ranges::to<std::string>();
}

// Returns the header of the answer set numbered number.
std::string answer_header(std::size_t number) {
    return "Answer: " + std::to_string(number) + " (Time: 0.001s)\n";
}

// Returns the lines of the answer set numbered number of five atoms, p(number,1) to p(number,5).
std::string small_answer_set(std::size_t number) {
    const std::string number_text = std::to_string(number);
    return answer_header(number) +
           entries_of(small_answer_set_atoms,
                      [&number_text](std::size_t argument) {
                          return "p(" + number_text + "," + std::to_string(argument) + ")";
                      }) +
           "\n";
}

// Returns the long, escape-heavy text of each string of the strings shape.
std::string escape_heavy_string() {
    return std::views::repeat(escape_heavy_text, escape_heavy_repeats) | std::views::join |
           std::ranges::to<std::string>();
}

// Returns the lines of the answer set numbered number of two atoms with a string, s(number,i,"…").
std::string strings_answer_set(std::size_t number, const std::string &text) {
    const std::string number_text = std::to_string(number);
    return answer_header(number) +
           entries_of(strings_per_answer_set,
                      [&number_text, &text](std::size_t argument) {
                          return "s(" + number_text + "," + std::to_string(argument) + ",\"" +
                                 text + "\")";
                      }) +
           "\n";
}

// Returns the lines of the improving answer set numbered number of count, whose cost is count down
// to 1 for the last.
std::string improving_answer_set(std::size_t number, std::size_t count) {
    return small_answer_set(number) + "Optimization: " + std::to_string(count - number + 1) + "\n";
}

// Returns the conclusion and the statistics of a satisfiable run of count answer sets.
std::string satisfiable_end(std::size_t count) {
    return "SATISFIABLE\n\nModels       : " + std::to_string(count) + "\n" +
           std::string{statistics_after_models};
}

// Returns the conclusion and the statistics of an optimisation of count answer sets whose last is
// proven optimal.
std::string optimum_end(std::size_t count) {
    return "OPTIMUM FOUND\n\nModels       : " + std::to_string(count) +
           "\n  Optimum    : yes\nOptimization : 1\n" + std::string{statistics_after_models};
}

// Returns a transcript of the answer sets that answer_set_of makes from the numbers from 1 to
// count, ending with end.
template <typename AnswerSetOf>
std::string transcript_of(std::size_t count, AnswerSetOf answer_set_of, std::string_view end) {
    return std::string{preamble} +
           (from_one_to(count) | std::views::transform(answer_set_of) | std::views::join |
            std::ranges::to<std::string>()) +
           std::string{end};
}

} // namespace

std::optional<TranscriptShape> transcript_shape_named(std::string_view name) {
    const auto *const found = std::ranges::find(named_shapes, name, &NamedShape::name);
    if (found == named_shapes.end()) {
        return std::nullopt;
    }
    return found->shape;
}

std::string generated_entry_line(std::size_t atoms) {
    return entries_of(atoms,
                      [](std::size_t argument) { return "p(" + std::to_string(argument) + ")"; });
}

std::string generated_transcript(TranscriptShape shape, std::size_t count) {
    switch (shape) {
    case TranscriptShape::many_small:
        return transcript_of(count, small_answer_set, satisfiable_end(count));
    case TranscriptShape::one_huge:
        return std::string{preamble} + answer_header(1) + generated_entry_line(count) + "\n" +
               satisfiable_end(1);
    case TranscriptShape::strings:
        return transcript_of(
            count,
            [text = escape_heavy_string()](std::size_t number) {
                return strings_answer_set(number, text);
            },
            satisfiable_end(count));
    case TranscriptShape::optimisation:
        return transcript_of(
            count, [count](std::size_t number) { return improving_answer_set(number, count); },
            optimum_end(count));
    }
    std::unreachable();
}
