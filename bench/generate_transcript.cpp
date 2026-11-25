#include "mkatoms/io.hpp"
#include "transcript_shapes.hpp"

#include <charconv>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <ranges>
#include <string_view>
#include <system_error>
#include <vector>

namespace {

// The usage that the transcript generator writes for a command line it cannot read.
constexpr std::string_view usage =
    "usage: generate_transcript many-small|one-huge|strings|optimisation COUNT\n";

// Returns the count that a text spells in decimal digits, if it spells one from 1 to the largest
// std::size_t.
std::optional<std::size_t> count_spelled_by(std::string_view text) {
    std::size_t count{};
    const auto [end, error] =
        std::from_chars(std::to_address(text.begin()), std::to_address(text.end()), count);
    if (error != std::errc{} || end != std::to_address(text.end()) || count == 0) {
        return std::nullopt;
    }
    return count;
}

// A transcript to generate: its shape and its count.
struct Generation {
    TranscriptShape shape;
    std::size_t count;
};

// Returns the transcript that the arguments after the program's name ask for, if they ask for one.
std::optional<Generation> generation_asked_by(const std::vector<std::string_view> &arguments) {
    if (arguments.size() != 2) {
        return std::nullopt;
    }
    return transcript_shape_named(arguments.front()).and_then([&arguments](TranscriptShape shape) {
        return count_spelled_by(arguments.back()).transform([shape](std::size_t count) {
            return Generation{.shape = shape, .count = count};
        });
    });
}

} // namespace

// Writes a clingo transcript of the shape and count that the arguments name to standard output.
// NOLINTNEXTLINE(bugprone-exception-escape): std::terminate names what ends the generator
int main(int argc, char **argv) {
    const std::vector<std::string_view> arguments =
        std::views::counted(argv, argc) | std::views::drop(1) |
        std::ranges::to<std::vector<std::string_view>>();
    const std::optional<Generation> generation = generation_asked_by(arguments);
    if (!generation) {
        // NOLINTNEXTLINE(cert-fio38-c,misc-non-copyable-objects): binds the stream; copies no FILE
        mkatoms::FileSink diagnostics{*stderr};
        static_cast<void>(diagnostics.write(usage));
        return EXIT_FAILURE;
    }
    // NOLINTNEXTLINE(cert-fio38-c,misc-non-copyable-objects): binds the stream; copies no FILE
    mkatoms::FileSink output{*stdout};
    return output.write(generated_transcript(generation->shape, generation->count)) ? EXIT_SUCCESS
                                                                                    : EXIT_FAILURE;
}
