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
    NamedShape{"many-small", TranscriptShape::many_small},
    NamedShape{"one-huge", TranscriptShape::one_huge},
    NamedShape{"strings", TranscriptShape::strings},
    NamedShape{"optimisation", TranscriptShape::optimisation},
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

// Appends the space that separates an entry from the one before it, if there is one before it.
void append_separator(std::string &transcript, std::size_t entry_number) {
    if (entry_number > 1) {
        transcript += ' ';
    }
}

// Appends the header of the answer set numbered number.
void append_answer_header(std::string &transcript, std::size_t number) {
    transcript += "Answer: ";
    transcript += std::to_string(number);
    transcript += " (Time: 0.001s)\n";
}

// Appends the entry line of the answer set numbered number: p(number,1) to p(number,5).
void append_small_entry_line(std::string &transcript, std::size_t number) {
    const std::string number_text = std::to_string(number);
    std::ranges::for_each(from_one_to(small_answer_set_atoms), [&](std::size_t argument) {
        append_separator(transcript, argument);
        transcript += "p(";
        transcript += number_text;
        transcript += ',';
        transcript += std::to_string(argument);
        transcript += ')';
    });
    transcript += '\n';
}

// Appends the conclusion SATISFIABLE and the statistics of a run of count answer sets.
void append_satisfiable_end(std::string &transcript, std::size_t count) {
    transcript += "SATISFIABLE\n\nModels       : ";
    transcript += std::to_string(count);
    transcript += '\n';
    transcript += statistics_after_models;
}

// Returns a transcript of count answer sets of five atoms each.
std::string many_small_transcript(std::size_t count) {
    std::string transcript{preamble};
    std::ranges::for_each(from_one_to(count), [&transcript](std::size_t number) {
        append_answer_header(transcript, number);
        append_small_entry_line(transcript, number);
    });
    append_satisfiable_end(transcript, count);
    return transcript;
}

// Returns a transcript of one answer set of count atoms, p(1) to p(count).
std::string one_huge_transcript(std::size_t count) {
    std::string transcript{preamble};
    append_answer_header(transcript, 1);
    std::ranges::for_each(from_one_to(count), [&transcript](std::size_t argument) {
        append_separator(transcript, argument);
        transcript += "p(";
        transcript += std::to_string(argument);
        transcript += ')';
    });
    transcript += '\n';
    append_satisfiable_end(transcript, 1);
    return transcript;
}

// Returns the long, escape-heavy text of each string of the strings shape.
std::string escape_heavy_string() {
    return std::views::repeat(escape_heavy_text, escape_heavy_repeats) | std::views::join |
           std::ranges::to<std::string>();
}

// Returns a transcript of count answer sets of two atoms, each with a long, escape-heavy string.
std::string strings_transcript(std::size_t count) {
    const std::string text = escape_heavy_string();
    std::string transcript{preamble};
    std::ranges::for_each(from_one_to(count), [&transcript, &text](std::size_t number) {
        append_answer_header(transcript, number);
        const std::string number_text = std::to_string(number);
        std::ranges::for_each(from_one_to(strings_per_answer_set), [&](std::size_t argument) {
            append_separator(transcript, argument);
            transcript += "s(";
            transcript += number_text;
            transcript += ',';
            transcript += std::to_string(argument);
            transcript += ",\"";
            transcript += text;
            transcript += "\")";
        });
        transcript += '\n';
    });
    append_satisfiable_end(transcript, count);
    return transcript;
}

// Returns a transcript of an optimisation's count improving answer sets, with costs from count
// down to 1, the last proven optimal.
std::string optimisation_transcript(std::size_t count) {
    std::string transcript{preamble};
    std::ranges::for_each(from_one_to(count), [&transcript, count](std::size_t number) {
        append_answer_header(transcript, number);
        append_small_entry_line(transcript, number);
        transcript += "Optimization: ";
        transcript += std::to_string(count - number + 1);
        transcript += '\n';
    });
    transcript += "OPTIMUM FOUND\n\nModels       : ";
    transcript += std::to_string(count);
    transcript += "\n  Optimum    : yes\nOptimization : 1\n";
    transcript += statistics_after_models;
    return transcript;
}

} // namespace

std::optional<TranscriptShape> transcript_shape_named(std::string_view name) {
    const auto found = std::ranges::find(named_shapes, name, &NamedShape::name);
    if (found == named_shapes.end()) {
        return std::nullopt;
    }
    return found->shape;
}

std::string generated_transcript(TranscriptShape shape, std::size_t count) {
    switch (shape) {
    case TranscriptShape::many_small:
        return many_small_transcript(count);
    case TranscriptShape::one_huge:
        return one_huge_transcript(count);
    case TranscriptShape::strings:
        return strings_transcript(count);
    case TranscriptShape::optimisation:
        return optimisation_transcript(count);
    }
    std::unreachable();
}
