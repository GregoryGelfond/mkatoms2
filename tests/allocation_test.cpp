#include "allocations.hpp"

#include "command.hpp"
#include "io.hpp"
#include "printing.hpp" // IWYU pragma: keep
#include "running.hpp"
#include "streaming.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdio>
#include <expected>
#include <optional>
#include <ranges>
#include <string>

namespace {

using mkatoms::io_chunk_bytes;
using mkatoms::LineReader;

// The arguments, after the program's name, of a run that exhausted memory stops.
constexpr std::array<const char *, 1> out_of_memory_arguments{"-x"};

// Runs the command with an argument while memory is exhausted, writing its diagnostics to a
// stream, and returns its exit status.
ExitStatus run_out_of_memory(std::FILE &stream) {
    ChunkedSource input{"", io_chunk_bytes};
    DiscardingSink output;
    mkatoms::FileSink diagnostics{stream};
    const ExhaustedMemory exhausted;
    return run_command(out_of_memory_arguments, input, output, diagnostics);
}

// Returns how many lines a reader gives, up to the end of the input or a read failure.
std::size_t lines_read(LineReader &reader) {
    std::size_t count = 0;
    while (reader.next().value_or(std::nullopt)) {
        ++count;
    }
    return count;
}

// Returns how many allocations a line reader makes reading as many lines of ten bytes as fit in a
// number of reads of io_chunk_bytes.
std::size_t allocations_to_read(std::size_t reads) {
    const std::string line = std::string(9, '0') + "\n";
    const std::size_t lines = reads * io_chunk_bytes / line.size();
    ChunkedSource source{std::views::repeat(line, lines) | std::views::join |
                             std::ranges::to<std::string>(),
                         io_chunk_bytes};
    const std::size_t before = allocations_made();
    LineReader reader{source};
    const std::size_t read = lines_read(reader);
    const std::size_t made = allocations_made() - before;
    REQUIRE(read == lines);
    return made;
}

} // namespace

TEST_CASE("exhausted memory is diagnosed as out of memory with exit status 4") {
    const File stream{std::tmpfile()};
    REQUIRE(stream != nullptr);
    CHECK(run_out_of_memory(*stream) == ExitStatus::resource_failure);
    REQUIRE(std::fseek(stream.get(), 0, SEEK_SET) == 0);
    CHECK(remaining_bytes(stream.get()) == "mkatoms: out of memory\n");
}

TEST_CASE("exhausted memory exits 4 when its diagnostic cannot be written") {
    const File directory = opened_directory();
    CHECK(run_out_of_memory(*directory) == ExitStatus::resource_failure);
}

TEST_CASE("a line reader's storage does not grow with its input") {
    CHECK(allocations_to_read(32) == allocations_to_read(4));
}
